#include "dbg.h"
#include "gen/state.gen.h"

sp_str_t proj_default_path(sp_mem_t mem) {
  sp_str_t storage = sp_fs_get_storage_path(mem);
  if (sp_str_empty(storage)) return sp_zero_s(sp_str_t);
  return sp_fs_join_path(mem, storage, sp_str_lit("debugger/state.json"));
}

static bool proj_load(sp_mem_t mem, sp_str_t path, state_t* out) {
  sp_str_t json = sp_zero;
  if (sp_io_read_file(mem, path, &json)) return false;
  return state_read(mem, json, out);
}

static u32 proj_find_file(dbg_t* dbg, sp_str_t path) {
  sp_da_for(dbg->files, it) {
    if (sp_str_equal(dbg->files[it].path, path)) return (u32)it;
  }
  return (u32)sp_da_size(dbg->files);
}

static state_project_t proj_capture(dbg_t* dbg, sp_mem_t mem) {
  state_project_t project = {
    .binary = dbg->binary,
    .args = dbg->args,
    .files = sp_da_new(mem, state_file_t),
    .breakpoints = sp_da_new(mem, state_breakpoint_t),
    .watches = sp_da_new(mem, sp_str_t),
    .views = sp_da_new(mem, state_view_t),
  };

  sp_da_for(dbg->files, it) {
    dbg_file_t* file = &dbg->files[it];
    if (!sp_fs_is_absolute(file->path)) continue;
    bool active = (u32)it == dbg->active_file;
    state_file_t entry = {
      .path = file->path,
      .line = active ? dbg->cursor.line : 0,
      .col = active ? dbg->cursor.col : 0,
      .scroll = active ? dbg->scroll : 0,
      .active = active,
    };
    sp_da_push(project.files, entry);
  }

  sp_da_for(dbg->breakpoints, it) {
    dbg_breakpoint_t* bp = &dbg->breakpoints[it];
    sp_str_t path = dbg->files[bp->file].path;
    if (!sp_fs_is_absolute(path)) continue;
    state_breakpoint_t entry = {
      .path = path,
      .line = bp->line,
      .enabled = bp->active,
      .condition = bp->condition,
    };
    sp_da_push(project.breakpoints, entry);
  }

  sp_da_for(dbg->exprs, it) {
    sp_da_push(project.watches, dbg->exprs[it]);
  }

  sp_ht_for_kv(dbg->watch_vizs, it) {
    state_view_t entry = {
      .name = wid_display(dbg->wids, *it.key),
      .viz = *it.val,
    };
    sp_da_push(project.views, entry);
  }

  sp_str_ht_for_kv(dbg->restored_vizs, it) {
    state_view_t entry = {
      .name = *it.key,
      .viz = *it.val,
    };
    sp_da_push(project.views, entry);
  }

  return project;
}

void proj_sync(dbg_t* dbg) {
  if (sp_str_empty(dbg->proj.path)) return;
  // Projects are keyed by binary; without one there is nothing to record.
  if (sp_str_empty(dbg->binary)) return;

  sp_mem_arena_marker_t marker = sp_mem_begin_scratch();
  sp_mem_t scratch = sp_mem_get_scratch();

  state_project_t project = proj_capture(dbg, scratch);

  state_t current = sp_zero;
  current.projects = sp_da_new(scratch, state_project_t);
  sp_da_push(current.projects, project);
  sp_str_t entry = state_write(scratch, &current);
  sp_hash_t hash = sp_hash_bytes(entry.data, entry.len, 0);
  if (hash == dbg->proj.hash && sp_fs_is_file(dbg->proj.path)) {
    sp_mem_end_scratch(marker);
    return;
  }

  state_t state = sp_zero;
  if (!proj_load(scratch, dbg->proj.path, &state)) {
    state.projects = sp_da_new(scratch, state_project_t);
  }

  bool replaced = false;
  sp_da_for(state.projects, it) {
    if (sp_str_equal(state.projects[it].binary, project.binary)) {
      state.projects[it] = project;
      replaced = true;
      break;
    }
  }
  if (!replaced) {
    sp_da_push(state.projects, project);
  }

  sp_fs_create_dir(sp_fs_parent_path(dbg->proj.path));
  if (!sp_fs_create_file_str(dbg->proj.path, state_write(scratch, &state))) {
    dbg->proj.hash = hash;
  }

  sp_mem_end_scratch(marker);
}

static state_project_t* proj_find(state_t* state, sp_str_t binary) {
  sp_da_for(state->projects, it) {
    if (sp_str_equal(state->projects[it].binary, binary)) return &state->projects[it];
  }
  return SP_NULLPTR;
}

static void proj_restore_breakpoint(dbg_t* dbg, state_breakpoint_t* bp) {
  if (!bp->line || sp_str_empty(bp->path)) return;
  u32 file = proj_find_file(dbg, bp->path);
  if (file >= sp_da_size(dbg->files)) return;
  if (dbg_find_breakpoint(dbg, file, bp->line)) return;

  dbg_toggle_breakpoint(dbg, file, bp->line);
  dbg_breakpoint_t* added = dbg_find_breakpoint(dbg, file, bp->line);
  added->condition = sp_str_copy(dbg->mem, bp->condition);
  if (!bp->enabled) {
    dbg_breakpoint_set_active(dbg, (u32)(added - dbg->breakpoints), false);
  }
}

static void proj_restore_watch(dbg_t* dbg, sp_str_t expr) {
  if (sp_str_empty(expr)) return;
  sp_da_for(dbg->exprs, it) {
    if (sp_str_equal(dbg->exprs[it], expr)) return;
  }
  dbg_watch_expr_add(dbg, sp_str_copy(dbg->mem, expr));
}

static void proj_restore_position(dbg_t* dbg, state_file_t* file) {
  u32 index = proj_find_file(dbg, file->path);
  if (index >= sp_da_size(dbg->files)) return;

  dbg_open_file(dbg, index);
  u32 num_lines = (u32)sp_da_size(dbg->files[index].hl.lines);
  if (!num_lines) return;

  dbg->cursor.line = sp_min(file->line, num_lines - 1);
  u32 len = dbg_line_len(dbg, dbg->cursor.line);
  dbg->cursor.col = len ? sp_min(file->col, len - 1) : 0;
  dbg->scroll = sp_min(file->scroll, num_lines - 1);
}

void proj_restore(dbg_t* dbg) {
  if (sp_str_empty(dbg->proj.path)) return;

  sp_mem_arena_marker_t marker = sp_mem_begin_scratch();
  sp_mem_t scratch = sp_mem_get_scratch();

  state_t state = sp_zero;
  if (!proj_load(scratch, dbg->proj.path, &state)) {
    sp_mem_end_scratch(marker);
    return;
  }

  state_project_t* project = proj_find(&state, dbg->binary);
  if (!project) {
    sp_mem_end_scratch(marker);
    return;
  }

  if (!sp_str_empty(project->args)) {
    dbg->args = sp_str_copy(dbg->mem, project->args);
  }

  state_file_t* active = SP_NULLPTR;
  sp_da_for(project->files, it) {
    state_file_t* file = &project->files[it];
    if (sp_str_empty(file->path)) continue;
    dbg_open_path(dbg, sp_str_copy(dbg->mem, file->path));
    if (file->active) {
      active = file;
    }
  }

  sp_da_for(project->breakpoints, it) {
    proj_restore_breakpoint(dbg, &project->breakpoints[it]);
  }

  sp_da_for(project->watches, it) {
    proj_restore_watch(dbg, project->watches[it]);
  }

  sp_da_for(project->views, it) {
    state_view_t* view = &project->views[it];
    if (sp_str_empty(view->name) || sp_str_empty(view->viz)) continue;
    sp_str_ht_insert(dbg->restored_vizs, sp_str_copy(dbg->mem, view->name), sp_str_copy(dbg->mem, view->viz));
  }

  if (active) {
    proj_restore_position(dbg, active);
  }

  sp_mem_end_scratch(marker);
}

void proj_attach(dbg_t* dbg, sp_str_t path) {
  if (sp_str_empty(path)) return;
  dbg->proj.path = path;
  proj_restore(dbg);
  proj_sync(dbg);
}

void proj_scan(dbg_t* dbg) {
  sp_da_clear(dbg->projects);
  if (sp_str_empty(dbg->proj.path)) return;

  sp_mem_arena_marker_t marker = sp_mem_begin_scratch();
  sp_mem_t scratch = sp_mem_get_scratch();

  state_t state = sp_zero;
  if (proj_load(scratch, dbg->proj.path, &state)) {
    sp_da_for(state.projects, it) {
      if (sp_str_empty(state.projects[it].binary)) continue;
      sp_da_push(dbg->projects, sp_intern_get_or_insert_str(dbg->intern, state.projects[it].binary));
    }
  }

  sp_mem_end_scratch(marker);
}

void proj_list(dbg_t* dbg) {
  proj_scan(dbg);

  sp_da_for(dbg->projects, it) {
    pick_add(&dbg->pick, (pick_entry_t) {
      .label = dbg->projects[it],
      .data = dbg_pick_data(DBG_PICK_PROJECT, (u32)it),
    });
  }
}
