#include "dbg.h"
#include "sp/sp_glob.h"

static const c8* dbg_source_socket =
"UTEST_F(sys_socket, recv_times_out_when_idle) {\n"
"  run_sys_socket_test(utest_result, (sys_socket_test_t) {\n"
"    .steps = {\n"
"      { .kind = SYS_SOCKET_STEP_RECV, .recv = { 8, SP_SYS_SOCKET_TIMEOUT, SP_NULLPTR, 50 } },\n"
"    },\n"
"  });\n"
"}\n"
"\n"
"UTEST_F(sys_socket, listen_assigns_and_reports_local_port) {\n"
"  sp_sys_ipv4_t addr = { .octets = { 127, 0, 0, 1 } };\n"
"  sp_sys_socket_t listener = SP_SYS_INVALID_SOCKET;\n"
"  ASSERT_EQ(sp_sys_socket_listen(addr, 1, &listener), 0);\n"
"\n"
"  u16 port = 0;\n"
"  EXPECT_EQ(sp_sys_socket_local_port(listener, &port), 0);\n"
"  EXPECT_NE(port, (u16)0);\n"
"\n"
"  sp_sys_socket_close(listener);\n"
"}\n"
"\n"
"UTEST_F(sys_socket, accept_times_out_when_nobody_connects) {\n"
"  sp_sys_ipv4_t addr = { .octets = { 127, 0, 0, 1 } };\n"
"  sp_sys_socket_t listener = SP_SYS_INVALID_SOCKET;\n"
"  ASSERT_EQ(sp_sys_socket_listen(addr, 1, &listener), 0);\n"
"\n"
"  sp_sys_socket_t accepted = SP_SYS_INVALID_SOCKET;\n"
"  EXPECT_EQ(sp_sys_socket_accept(listener, 50, &accepted), 1);\n"
"  EXPECT_EQ(accepted, SP_SYS_INVALID_SOCKET);\n"
"\n"
"  sp_sys_socket_close(listener);\n"
"}\n"
"\n"
"UTEST_F(sys_socket, connect_refused_when_nothing_listens) {\n"
"  sp_sys_ipv4_t addr = { .octets = { 127, 0, 0, 1 } };\n"
"  sp_sys_socket_t listener = SP_SYS_INVALID_SOCKET;\n"
"  ASSERT_EQ(sp_sys_socket_listen(addr, 1, &listener), 0);\n"
"\n"
"  u16 port = 0;\n"
"  ASSERT_EQ(sp_sys_socket_local_port(listener, &port), 0);\n"
"  sp_sys_socket_close(listener);\n"
"\n"
"  sp_sys_ipv4_t dial = { .octets = { 127, 0, 0, 1 }, .port = port };\n"
"  sp_sys_socket_t client = SP_SYS_INVALID_SOCKET;\n"
"  EXPECT_EQ(sp_sys_socket_connect(dial, 2000, &client), -1);\n"
"  EXPECT_EQ(client, SP_SYS_INVALID_SOCKET);\n"
"}\n";

static const c8* dbg_source_proto =
"sp_err_t proto_read_frame(sp_io_reader_t* io, proto_frame_t* frame) {\n"
"  u8 header [PROTO_HEADER_SIZE] = sp_zero;\n"
"  sp_err_t err = sp_io_read_exact(io, header, sizeof(header));\n"
"  if (err) return err;\n"
"\n"
"  frame->kind = (proto_frame_kind_t)header[0];\n"
"  frame->len = proto_read_u32(header + 1);\n"
"  if (frame->len > PROTO_MAX_FRAME) {\n"
"    return SP_ERR_PROTO_FRAME_TOO_LARGE;\n"
"  }\n"
"\n"
"  frame->data = sp_alloc_n(frame->mem, u8, frame->len);\n"
"  return sp_io_read_exact(io, frame->data, frame->len);\n"
"}\n"
"\n"
"sp_err_t proto_write_frame(sp_io_writer_t* io, proto_frame_t frame) {\n"
"  u8 header [PROTO_HEADER_SIZE] = sp_zero;\n"
"  header[0] = (u8)frame.kind;\n"
"  proto_write_u32(header + 1, frame.len);\n"
"\n"
"  sp_err_t err = sp_io_write(io, header, sizeof(header));\n"
"  if (err) return err;\n"
"  return sp_io_write(io, frame.data, frame.len);\n"
"}\n";

static const c8* dbg_source_main =
"s32 run(s32 num_args, const c8** args) {\n"
"  sp_mem_heap_t* heap = sp_mem_heap_new();\n"
"  sp_mem_t mem = sp_mem_heap_as_allocator(heap);\n"
"\n"
"  server_t server = sp_zero;\n"
"  server_init(&server, mem);\n"
"\n"
"  while (true) {\n"
"    server_poll(&server, SERVER_POLL_TIMEOUT_MS);\n"
"    server_flush(&server);\n"
"  }\n"
"\n"
"  return SP_OK;\n"
"}\n"
"SP_MAIN(run)\n";

static void dbg_refresh_watches(dbg_t* dbg);
static void dbg_watch_reset(dbg_t* dbg);
static void dbg_frames_reset(dbg_t* dbg);

static void dbg_add_file(dbg_t* dbg, sp_str_t name, const c8* source) {
  sp_str_t text = sp_cstr_as_str(source);
  dbg_file_t file = {
    .name = name,
    .path = name,
    .text = text,
    .hl = hl_highlight(&dbg->hl, dbg->mem, text),
  };
  sp_da_push(dbg->files, file);
}

void dbg_init(dbg_t* dbg, sp_mem_t mem, sp_intern_t* intern) {
  dbg->mem = mem;
  dbg->intern = intern;
  hl_init(&dbg->hl, mem, intern);
  dbg->files = sp_da_new(mem, dbg_file_t);
  dbg->watches = sp_da_new(mem, dbg_watch_t);
  dbg->breakpoints = sp_da_new(mem, dbg_breakpoint_t);
  dbg->frames = sp_da_new(mem, dbg_frame_t);
  pick_init(&dbg->pick, mem);
  sp_for(it, 2) {
    dbg->index[it].paths = sp_da_new(mem, sp_str_t);
    sp_mutex_init(&dbg->index[it].job.mutex, SP_MUTEX_PLAIN);
  }
  dbg->pick_scan = -1;
  dbg->edit.text = sp_da_new(mem, c8);
  dbg->exprs = sp_da_new(mem, sp_str_t);
  dbg->tops = sp_da_new(mem, dbg_top_t);
  dbg->projects = sp_da_new(mem, sp_str_t);
  dbg->wids = wid_table_new(mem, intern);
  dbg->series = series_new(mem);
  sp_ht_init(mem, dbg->watch_modes);
  sp_ht_init(mem, dbg->watch_vizs);
  sp_ht_init(mem, dbg->watch_expands);
  sp_str_ht_init(mem, dbg->restored_vizs);
  dbg->watch_count = 64;
  dbg->watch_dirty = true;
  dbg->scrolloff = 5;
  sp_str_ht_init(mem, dbg->previews);
  dbg->root = sp_fs_get_cwd(mem);

  dbg->active_file = 0;
  dbg->current_file = 0;
  dbg->current_line = 0;
}

void dbg_demo(dbg_t* dbg) {
  dbg->binary = sp_str_lit("/home/spader/source/proto/build/bin/server");
  dbg_add_file(dbg, sp_str_lit("socket.c"), dbg_source_socket);
  dbg_add_file(dbg, sp_str_lit("proto.c"), dbg_source_proto);
  dbg_add_file(dbg, sp_str_lit("main.c"), dbg_source_main);
}

dbg_file_t* dbg_active_file(dbg_t* dbg) {
  if (dbg->active_file >= sp_da_size(dbg->files)) return SP_NULLPTR;
  return &dbg->files[dbg->active_file];
}

dbg_breakpoint_t* dbg_find_breakpoint(dbg_t* dbg, u32 file, u32 line) {
  sp_da_for(dbg->breakpoints, it) {
    dbg_breakpoint_t* bp = &dbg->breakpoints[it];
    if (bp->file == file && bp->line == line) {
      return bp;
    }
  }
  return SP_NULLPTR;
}

u64 dbg_pick_data(dbg_pick_kind_t kind, u32 index) {
  return ((u64)kind << 32) | (u64)index;
}

dbg_pick_kind_t dbg_pick_kind(u64 data) {
  return (dbg_pick_kind_t)(data >> 32);
}

u32 dbg_pick_index(u64 data) {
  return (u32)data;
}

static sp_str_t dbg_full_path(dbg_t* dbg, sp_mem_t mem, sp_str_t path) {
  if (sp_fs_is_absolute(path)) return path;
  return sp_fs_join_path(mem, sp_str_strip_right(dbg->root, sp_str_lit("/")), path);
}

sp_str_t dbg_display_path(dbg_t* dbg, sp_str_t path) {
  sp_str_t root = sp_str_strip_right(dbg->root, sp_str_lit("/"));
  if (sp_str_empty(root)) return path;
  if (path.len <= root.len + 1) return path;
  if (!sp_str_starts_with(path, root)) return path;
  if (path.data[root.len] != '/') return path;
  return sp_str_sub(path, (s32)root.len + 1, (s32)(path.len - root.len - 1));
}

static void dbg_scan_prune(sp_fs_it_t* it) {
  if (sp_da_empty(it->stack)) return;
  sp_fs_it_frame_t* top = sp_da_back(it->stack);
  if (!sp_str_equal(top->path, it->entry.path)) return;
  sp_sys_fs_it_close(&top->sys);
  sp_da_pop(it->stack);
}

static void dbg_scan_load_gitignore(sp_mem_t mem, sp_glob_set_t* ignores, sp_str_t root) {
  sp_str_t content = sp_zero;
  if (sp_io_read_file(mem, sp_fs_join_path(mem, root, sp_str_lit(".gitignore")), &content)) {
    return;
  }

  sp_da(sp_str_t) lines = sp_str_split_c8(mem, content, '\n');
  sp_da_for(lines, it) {
    sp_str_t line = sp_str_strip_right(sp_str_trim(lines[it]), sp_str_lit("/"));
    if (sp_str_empty(line)) continue;
    if (sp_str_at(line, 0) == '#') continue;
    if (sp_str_at(line, 0) == '/') line = sp_str_sub(line, 1, (s32)line.len - 1);
    sp_glob_set_add_str(ignores, line);
  }
}

static bool dbg_is_binary(sp_str_t path) {
  sp_io_file_reader_t reader = sp_zero;
  if (sp_io_file_reader_from_path(&reader, path)) return false;

  u8 magic [4] = sp_zero;
  u64 bytes_read = 0;
  sp_err_t err = sp_io_read(&reader.base, magic, sizeof(magic), &bytes_read);
  sp_io_file_reader_close(&reader);

  if (err || bytes_read != sizeof(magic)) return false;
  if (magic[0] == 0x7f && magic[1] == 'E' && magic[2] == 'L' && magic[3] == 'F') return true;
  if (magic[0] == 0xcf && magic[1] == 0xfa && magic[2] == 0xed && magic[3] == 0xfe) return true;
  if (magic[0] == 0xca && magic[1] == 0xfe && magic[2] == 0xba && (magic[3] == 0xbe || magic[3] == 0xbf)) return true;
  return false;
}

// One stat beats opening the file: only files with an exec bit get the
// four-byte magic read, which weeds out scripts.
static bool dbg_is_exec(sp_str_t path) {
  sp_sys_file_meta_t meta = sp_zero;
  if (sp_sys_get_path_metadata_s(sp_sys_get_root(0), path, &meta)) return false;
  return (meta.raw_attrs & 0111) != 0;
}

// See through a symlink for the binaries scan, but only when the target
// stays inside the project: build systems commonly link a stable name
// (bootstrap, build) to a store path, and the linked spelling is the one
// worth saving. Returns the kind the entry should be treated as; directories
// are pushed onto the walk unless the target is already on the stack, which
// breaks symlink cycles.
static sp_fs_kind_t dbg_scan_follow(dbg_scan_job_t* job, sp_fs_it_t* it) {
  c8 buf [SP_PATH_MAX] = sp_zero;
  s64 len = sp_sys_canonicalize_path_s(it->entry.path, buf, SP_PATH_MAX);
  if (len <= 0) return SP_FS_KIND_NONE;

  sp_str_t real = sp_str(buf, (u32)len);
  if (real.len <= job->real_root.len) return SP_FS_KIND_NONE;
  if (!sp_str_starts_with(real, job->real_root)) return SP_FS_KIND_NONE;
  if (real.data[job->real_root.len] != '/') return SP_FS_KIND_NONE;

  sp_sys_file_meta_t meta = sp_zero;
  if (sp_sys_get_path_metadata_s(sp_sys_get_root(0), it->entry.path, &meta)) return SP_FS_KIND_NONE;

  if (meta.kind == SP_FS_KIND_DIR) {
    sp_da_for(it->stack, jt) {
      sp_sys_file_meta_t frame = sp_zero;
      if (sp_sys_get_path_metadata_s(sp_sys_get_root(0), it->stack[jt].path, &frame)) continue;
      if (frame.id == meta.id && frame.device == meta.device) return SP_FS_KIND_NONE;
    }
    sp_fs_it_push(it, it->entry.path);
    return SP_FS_KIND_NONE;
  }
  return meta.kind;
}

static s32 dbg_scan_thread(void* userdata) {
  dbg_scan_job_t* job = (dbg_scan_job_t*)userdata;
  sp_mem_t mem = job->mem;
  sp_str_t root = job->root;

  sp_glob_set_t* ignores = sp_glob_set_new(mem);
  sp_glob_set_add(ignores, ".git");
  if (!job->binaries) {
    dbg_scan_load_gitignore(mem, ignores, root);
  }
  sp_glob_set_build(ignores);

  sp_fs_it_t it = sp_fs_it_new_recursive(mem, root);
  for (; sp_fs_it_valid(&it); sp_fs_it_next(&it)) {
    if (sp_atomic_s32_get(&job->cancel)) break;

    sp_str_t rel = sp_str_sub(it.entry.path, (s32)root.len + 1, (s32)(it.entry.path.len - root.len - 1));
    bool ignored = sp_glob_set_match(ignores, rel) || sp_glob_set_match(ignores, it.entry.name);

    sp_fs_kind_t kind = it.entry.kind;
    if (kind == SP_FS_KIND_SYMLINK && job->binaries && !ignored) {
      kind = dbg_scan_follow(job, &it);
    }

    if (kind == SP_FS_KIND_DIR) {
      if (ignored) {
        dbg_scan_prune(&it);
      }
      continue;
    }

    if (kind != SP_FS_KIND_FILE) continue;
    if (ignored) continue;
    if (job->binaries) {
      if (!sp_str_empty(sp_fs_get_ext(it.entry.name))) continue;
      if (!dbg_is_exec(it.entry.path)) continue;
      if (!dbg_is_binary(it.entry.path)) continue;
    }

    sp_mutex_lock(&job->mutex);
    sp_da_push(job->queue, rel);
    sp_mutex_unlock(&job->mutex);
  }
  sp_fs_it_deinit(&it);

  sp_atomic_s32_set(&job->done, 1);
  return 0;
}

static void dbg_scan_join(dbg_scan_job_t* job) {
  if (job->joined) return;
  sp_thread_join(&job->thread);
  job->joined = true;
}

static void dbg_scan_job_cleanup(dbg_scan_job_t* job) {
  dbg_scan_join(job);
  sp_mem_heap_destroy(job->heap);
  job->heap = SP_NULLPTR;
  job->queue = SP_NULLPTR;
  job->running = false;
}

static dbg_index_t* dbg_index_get(dbg_t* dbg, bool binaries) {
  return &dbg->index[binaries ? 1 : 0];
}

static void dbg_index_pick_add(dbg_t* dbg, bool binaries, sp_str_t rel, u32 index) {
  pick_add(&dbg->pick, (pick_entry_t) {
    .label = rel,
    .data = dbg_pick_data(binaries ? DBG_PICK_BINARY : DBG_PICK_PATH, index),
  });
}

// Drained paths land in the index (and pick entries when attached), but the
// visible matches never reshuffle while results trickle in: they fold in on
// a user action or when the build completes.
static void dbg_index_drain(dbg_t* dbg, bool binaries) {
  dbg_index_t* index = dbg_index_get(dbg, binaries);
  if (index->state != DBG_INDEX_BUILDING) return;
  dbg_scan_job_t* job = &index->job;
  bool attached = dbg->pick_scan == (binaries ? 1 : 0);

  // Read done before draining: everything the thread produced is already in
  // the queue by the time it flips the flag, so a true here means this drain
  // is the last one.
  bool done = sp_atomic_s32_get(&job->done) != 0;

  sp_mem_arena_marker_t marker = sp_mem_begin_scratch();
  sp_da(sp_str_t) drained = sp_da_new(sp_mem_get_scratch(), sp_str_t);

  sp_mutex_lock(&job->mutex);
  sp_da_for(job->queue, it) {
    sp_da_push(drained, job->queue[it]);
  }
  sp_da_clear(job->queue);
  sp_mutex_unlock(&job->mutex);

  sp_da_for(drained, it) {
    sp_str_t rel = sp_intern_get_or_insert_str(dbg->intern, drained[it]);
    sp_da_push(index->paths, rel);
    if (attached) {
      dbg_index_pick_add(dbg, binaries, rel, (u32)sp_da_size(index->paths) - 1);
    }
  }
  sp_mem_end_scratch(marker);

  if (done) {
    dbg_scan_job_cleanup(job);
    index->state = DBG_INDEX_READY;
    if (attached) {
      pick_refresh(&dbg->pick);
    }
  }
}

static void dbg_index_stop(dbg_t* dbg, bool binaries) {
  dbg_index_t* index = dbg_index_get(dbg, binaries);
  if (!index->job.running) return;
  sp_atomic_s32_set(&index->job.cancel, 1);
  dbg_scan_job_cleanup(&index->job);
  index->state = DBG_INDEX_EMPTY;
}

// Kick off a build for the current root unless one is ready or in flight.
static void dbg_index_ensure(dbg_t* dbg, bool binaries) {
  dbg_index_t* index = dbg_index_get(dbg, binaries);
  sp_str_t root = sp_str_strip_right(dbg->root, sp_str_lit("/"));

  if (index->state != DBG_INDEX_EMPTY && sp_str_equal(index->root, root)) return;

  dbg_index_stop(dbg, binaries);
  sp_da_clear(index->paths);
  index->root = sp_str_copy(dbg->mem, root);

  dbg_scan_job_t* job = &index->job;
  job->heap = sp_mem_heap_new();
  job->mem = sp_mem_heap_as_allocator(job->heap);
  job->queue = sp_da_new(job->mem, sp_str_t);
  job->root = sp_str_copy(job->mem, root);
  job->binaries = binaries;

  c8 buf [SP_PATH_MAX] = sp_zero;
  s64 len = sp_sys_canonicalize_path_s(root, buf, SP_PATH_MAX);
  job->real_root = len > 0 ? sp_str_copy(job->mem, sp_str(buf, (u32)len)) : job->root;
  sp_atomic_s32_set(&job->cancel, 0);
  sp_atomic_s32_set(&job->done, 0);
  job->joined = false;
  job->running = true;
  sp_thread_init(&job->thread, dbg_scan_thread, job);
  index->state = DBG_INDEX_BUILDING;
}

void dbg_index_start(dbg_t* dbg) {
  dbg_index_ensure(dbg, false);
  dbg_index_ensure(dbg, true);
}

void dbg_scan_finish(dbg_t* dbg) {
  sp_for(it, 2) {
    bool binaries = it == 1;
    dbg_index_t* index = dbg_index_get(dbg, binaries);
    if (index->state != DBG_INDEX_BUILDING) continue;
    dbg_scan_join(&index->job);
    dbg_index_drain(dbg, binaries);
  }
  pick_refresh(&dbg->pick);
}

void dbg_scan(dbg_t* dbg, bool binaries) {
  dbg_index_ensure(dbg, binaries);
  dbg->pick_scan = binaries ? 1 : 0;

  dbg_index_t* index = dbg_index_get(dbg, binaries);
  sp_da_for(index->paths, it) {
    dbg_index_pick_add(dbg, binaries, index->paths[it], (u32)it);
  }
}

void dbg_open_path(dbg_t* dbg, sp_str_t path) {
  sp_str_t full = dbg_full_path(dbg, dbg->mem, path);

  sp_da_for(dbg->files, it) {
    if (sp_str_equal(dbg->files[it].path, full)) {
      dbg_open_file(dbg, (u32)it);
      return;
    }
  }

  sp_str_t text = sp_zero;
  if (sp_io_read_file(dbg->mem, full, &text)) {
    sp_log_err("could not read {}", sp_fmt_str(full));
    return;
  }

  dbg_file_t file = {
    .name = sp_fs_get_name(full),
    .path = full,
    .text = text,
    .hl = hl_highlight(&dbg->hl, dbg->mem, text),
  };
  sp_da_push(dbg->files, file);
  dbg_open_file(dbg, (u32)sp_da_size(dbg->files) - 1);
}

#define DBG_PREVIEW_MAX_BYTES (128 * 1024)

hl_source_t* dbg_preview_path(dbg_t* dbg, sp_str_t path) {
  sp_str_t key = sp_intern_get_or_insert_str(dbg->intern, path);
  dbg_preview_t* cached = sp_str_ht_get(dbg->previews, key);
  if (cached) return cached->ok ? &cached->hl : SP_NULLPTR;

  sp_mem_arena_marker_t marker = sp_mem_begin_scratch();
  sp_mem_t scratch = sp_mem_get_scratch();
  sp_str_t full = dbg_full_path(dbg, scratch, path);

  dbg_preview_t preview = sp_zero;
  sp_str_t text = sp_zero;
  if (!sp_io_read_file(scratch, full, &text) && text.len <= DBG_PREVIEW_MAX_BYTES) {
    sp_str_t kept = sp_str_copy(dbg->mem, text);
    preview.hl = hl_highlight(&dbg->hl, dbg->mem, kept);
    preview.ok = true;
  }
  sp_mem_end_scratch(marker);

  sp_str_ht_insert(dbg->previews, key, preview);
  cached = sp_str_ht_get(dbg->previews, key);
  return cached->ok ? &cached->hl : SP_NULLPTR;
}

static u32 dbg_num_lines(dbg_t* dbg) {
  dbg_file_t* file = dbg_active_file(dbg);
  if (!file) return 0;
  return (u32)sp_da_size(file->hl.lines);
}

static void dbg_follow_cursor(dbg_t* dbg) {
  if (!dbg->view_lines) return;
  u32 num_lines = dbg_num_lines(dbg);
  u32 max_scroll = num_lines > dbg->view_lines ? num_lines - dbg->view_lines : 0;
  u32 off = dbg->scrolloff;
  if (off * 2 >= dbg->view_lines) {
    u32 half = dbg->view_lines / 2;
    u32 target = dbg->cursor.line > half ? dbg->cursor.line - half : 0;
    dbg->scroll = sp_min(target, max_scroll);
    return;
  }
  if (dbg->cursor.line < dbg->scroll + off) {
    dbg->scroll = dbg->cursor.line > off ? dbg->cursor.line - off : 0;
  }
  else if (dbg->cursor.line + off >= dbg->scroll + dbg->view_lines) {
    dbg->scroll = sp_min(dbg->cursor.line + off - dbg->view_lines + 1, max_scroll);
  }
}

static void dbg_clamp_col(dbg_t* dbg) {
  u32 len = dbg_line_len(dbg, dbg->cursor.line);
  u32 max_col = len ? len - 1 : 0;
  dbg->cursor.col = sp_min(dbg->cursor.col, max_col);
}

// Slide the watch window so the cursor stays visible. The add row (index
// watch_total) renders after the window; treat it as following the last
// real row so jumping to it still reveals the tail.
static void dbg_watch_follow(dbg_t* dbg) {
  if (!dbg->watch_total) return;
  u64 row = sp_min(dbg->watch_cursor, dbg->watch_total - 1);
  u32 view = dbg->watch_view ? dbg->watch_view : dbg->watch_count;
  if (!view) view = 1;
  u64 first = dbg->watch_first;
  if (row < first) {
    first = row;
  }
  else if (row >= first + view) {
    first = row - view + 1;
  }
  dbg_watch_window(dbg, first, view);
}

static bool dbg_search_forward(dbg_t* dbg, sp_str_t needle, dbg_cursor_t from, dbg_cursor_t* out) {
  dbg_file_t* file = dbg_active_file(dbg);
  if (!file || sp_str_empty(needle)) return false;
  u32 num_lines = (u32)sp_da_size(file->hl.lines);
  if (!num_lines) return false;

  sp_for(it, num_lines + 1) {
    u32 line = (from.line + it) % num_lines;
    u32 start = it ? 0 : from.col;
    sp_str_t text = file->hl.lines[line].text;
    if (start >= text.len) continue;
    s32 found = sp_str_find(sp_str_sub(text, (s32)start, (s32)(text.len - start)), needle);
    if (found != SP_STR_NO_MATCH) {
      *out = (dbg_cursor_t) { .line = line, .col = start + (u32)found };
      return true;
    }
  }
  return false;
}

static bool dbg_search_line_last(sp_str_t text, sp_str_t needle, u32 limit, u32* out) {
  bool found = false;
  u32 from = 0;
  while (from < limit && from + needle.len <= text.len) {
    s32 it = sp_str_find(sp_str_sub(text, (s32)from, (s32)(text.len - from)), needle);
    if (it == SP_STR_NO_MATCH) break;
    u32 pos = from + (u32)it;
    if (pos >= limit) break;
    *out = pos;
    found = true;
    from = pos + 1;
  }
  return found;
}

static bool dbg_search_backward(dbg_t* dbg, sp_str_t needle, dbg_cursor_t from, dbg_cursor_t* out) {
  dbg_file_t* file = dbg_active_file(dbg);
  if (!file || sp_str_empty(needle)) return false;
  u32 num_lines = (u32)sp_da_size(file->hl.lines);
  if (!num_lines) return false;

  sp_for(it, num_lines + 1) {
    u32 line = (from.line + num_lines - (u32)it % num_lines) % num_lines;
    sp_str_t text = file->hl.lines[line].text;
    u32 limit = it ? text.len : from.col;
    u32 col = 0;
    if (dbg_search_line_last(text, needle, limit, &col)) {
      *out = (dbg_cursor_t) { .line = line, .col = col };
      return true;
    }
  }
  return false;
}

static void dbg_search_jump(dbg_t* dbg, dbg_cursor_t match) {
  dbg->cursor = match;
  dbg_follow_cursor(dbg);
}

static void dbg_search_restore(dbg_t* dbg) {
  dbg->cursor = dbg->search_origin;
  dbg->scroll = dbg->search_scroll;
}

static void dbg_search_update(dbg_t* dbg) {
  sp_str_t query = {
    .data = dbg->edit.text,
    .len = (u32)sp_da_size(dbg->edit.text),
  };
  dbg_cursor_t match = sp_zero;
  if (!sp_str_empty(query) && dbg_search_forward(dbg, query, dbg->search_origin, &match)) {
    dbg_search_jump(dbg, match);
  }
  else {
    dbg_search_restore(dbg);
  }
}

static void dbg_edit_open(dbg_t* dbg, dbg_edit_target_t target, sp_str_t text) {
  dbg->edit.open = true;
  dbg->edit.target = target;
  sp_da_clear(dbg->edit.text);
  sp_for(it, text.len) {
    sp_da_push(dbg->edit.text, text.data[it]);
  }
}

static void dbg_watch_expand_toggle(dbg_t* dbg, u32 index) {
  if (index >= sp_da_size(dbg->watches)) return;
  dbg_watch_t* row = &dbg->watches[index];
  if (!row->expandable) return;
  bool* state = sp_ht_getp(dbg->watch_expands, row->id);
  if (state) {
    *state = !*state;
  }
  else {
    sp_ht_insert(dbg->watch_expands, row->id, true);
  }
  dbg->watch_dirty = true;
  dbg_watch_window(dbg, dbg->watch_first, dbg->watch_count);
}

void dbg_apply(dbg_t* dbg, act_t action) {
  switch (action.kind) {
    case ACT_NONE: {
    } break;
    case ACT_CURSOR_MOVE: {
      switch (dbg->panel) {
        case DBG_PANEL_SOURCE: {
          u32 num_lines = dbg_num_lines(dbg);
          if (!num_lines) break;
          s32 line = sp_clamp((s32)dbg->cursor.line + action.move.dy, 0, (s32)num_lines - 1);
          dbg->cursor.line = (u32)line;
          u32 len = dbg_line_len(dbg, dbg->cursor.line);
          s32 max_col = len ? (s32)len - 1 : 0;
          s32 col = sp_clamp((s32)dbg->cursor.col + action.move.dx, 0, max_col);
          dbg->cursor.col = (u32)col;
          dbg_follow_cursor(dbg);
        } break;
        case DBG_PANEL_SESSION: {
          s32 row = sp_clamp((s32)dbg->session_cursor + action.move.dy, 0, DBG_SESSION_COUNT - 1);
          dbg->session_cursor = (u32)row;
        } break;
        case DBG_PANEL_WATCHES: {
          s64 row = sp_clamp((s64)dbg->watch_cursor + action.move.dy, 0, (s64)dbg->watch_total);
          dbg->watch_cursor = (u64)row;
          dbg_watch_follow(dbg);
        } break;
        case DBG_PANEL_STACK: {
          u32 num = (u32)sp_da_size(dbg->frames);
          if (!num) break;
          s32 row = sp_clamp((s32)dbg->frame_cursor + action.move.dy, 0, (s32)num - 1);
          dbg->frame_cursor = (u32)row;
        } break;
        case DBG_PANEL_BREAKPOINTS: {
          u32 num = (u32)sp_da_size(dbg->breakpoints);
          if (!num) break;
          s32 row = sp_clamp((s32)dbg->bp_cursor + action.move.dy, 0, (s32)num - 1);
          dbg->bp_cursor = (u32)row;
        } break;
        case DBG_PANEL_COUNT: break;
      }
    } break;
    case ACT_CURSOR_TOP:
    case ACT_CURSOR_BOTTOM: {
      bool top = action.kind == ACT_CURSOR_TOP;
      switch (dbg->panel) {
        case DBG_PANEL_SOURCE: {
          u32 num_lines = dbg_num_lines(dbg);
          if (!num_lines) break;
          dbg->cursor.line = top ? 0 : num_lines - 1;
          dbg_clamp_col(dbg);
          dbg_follow_cursor(dbg);
        } break;
        case DBG_PANEL_SESSION: {
          dbg->session_cursor = top ? 0 : DBG_SESSION_COUNT - 1;
        } break;
        case DBG_PANEL_WATCHES: {
          dbg->watch_cursor = top ? 0 : dbg->watch_total;
          dbg_watch_follow(dbg);
        } break;
        case DBG_PANEL_STACK: {
          u32 num = (u32)sp_da_size(dbg->frames);
          dbg->frame_cursor = (top || !num) ? 0 : num - 1;
        } break;
        case DBG_PANEL_BREAKPOINTS: {
          u32 num = (u32)sp_da_size(dbg->breakpoints);
          dbg->bp_cursor = (top || !num) ? 0 : num - 1;
        } break;
        case DBG_PANEL_COUNT: break;
      }
    } break;
    case ACT_PANEL_NEXT: {
      dbg->panel = (dbg_panel_t)((dbg->panel + 1) % DBG_PANEL_COUNT);
    } break;
    case ACT_CONFIRM: {
      switch (dbg->panel) {
        case DBG_PANEL_SOURCE: {
        } break;
        case DBG_PANEL_SESSION: {
          if (dbg->session_cursor == DBG_SESSION_EXE) {
            pick_open(&dbg->pick);
            dbg_scan(dbg, true);
          }
          else {
            dbg_edit_open(dbg, DBG_EDIT_ARGS, dbg->args);
          }
        } break;
        case DBG_PANEL_WATCHES: {
          if (dbg->watch_cursor >= dbg->watch_total) {
            dbg_edit_open(dbg, DBG_EDIT_WATCH, sp_zero_s(sp_str_t));
          }
          else if (dbg->watch_cursor >= dbg->watch_first) {
            dbg_watch_expand_toggle(dbg, (u32)(dbg->watch_cursor - dbg->watch_first));
          }
        } break;
        case DBG_PANEL_STACK: {
          dbg_frame_select(dbg, dbg->frame_cursor);
        } break;
        case DBG_PANEL_BREAKPOINTS: {
          if (dbg->bp_cursor >= sp_da_size(dbg->breakpoints)) break;
          dbg_breakpoint_set_active(dbg, dbg->bp_cursor, !dbg->breakpoints[dbg->bp_cursor].active);
        } break;
        case DBG_PANEL_COUNT: break;
      }
    } break;
    case ACT_SCROLL: {
      u32 num_lines = dbg_num_lines(dbg);
      u32 max_scroll = num_lines ? num_lines - 1 : 0;
      if (dbg->view_lines) {
        max_scroll = num_lines > dbg->view_lines ? num_lines - dbg->view_lines : 0;
      }
      s32 scroll = sp_clamp((s32)dbg->scroll + action.scroll.lines, 0, (s32)max_scroll);
      dbg->scroll = (u32)scroll;
    } break;
    case ACT_BP_TOGGLE: {
      if (sp_da_empty(dbg->files)) break;
      dbg_toggle_breakpoint(dbg, dbg->active_file, dbg->cursor.line + 1);
    } break;
    case ACT_BP_ACTIVE: {
      dbg_breakpoint_set_active(dbg, action.bp.index, action.bp.active);
    } break;
    case ACT_RUN: {
      dbg_run(dbg);
    } break;
    case ACT_NEXT: {
      if (dbg->bk) bk_next(dbg->bk);
    } break;
    case ACT_STEP_IN: {
      if (dbg->bk) bk_step_in(dbg->bk);
    } break;
    case ACT_STEP_OUT: {
      if (dbg->bk) bk_step_out(dbg->bk);
    } break;
    case ACT_CONTINUE: {
      if (dbg->bk) bk_continue(dbg->bk);
    } break;
    case ACT_PAUSE: {
      if (dbg->bk) bk_pause(dbg->bk);
    } break;
    case ACT_FRAME_SELECT: {
      dbg_frame_select(dbg, action.frame.index);
    } break;
    case ACT_FILE_CLOSE: {
      dbg_close_file(dbg, dbg->active_file);
    } break;
    case ACT_SEARCH: {
      if (!dbg_active_file(dbg)) break;
      dbg->search_origin = dbg->cursor;
      dbg->search_scroll = dbg->scroll;
      dbg_edit_open(dbg, DBG_EDIT_SEARCH, sp_zero_s(sp_str_t));
    } break;
    case ACT_SEARCH_NEXT: {
      dbg_cursor_t from = { .line = dbg->cursor.line, .col = dbg->cursor.col + 1 };
      dbg_cursor_t match = sp_zero;
      if (dbg_search_forward(dbg, dbg->search, from, &match)) {
        dbg_search_jump(dbg, match);
      }
    } break;
    case ACT_SEARCH_PREV: {
      dbg_cursor_t match = sp_zero;
      if (dbg_search_backward(dbg, dbg->search, dbg->cursor, &match)) {
        dbg_search_jump(dbg, match);
      }
    } break;
    case ACT_ARGS_EDIT: {
      dbg_edit_open(dbg, DBG_EDIT_ARGS, dbg->args);
    } break;
    case ACT_WATCH_EDIT: {
      dbg_edit_open(dbg, DBG_EDIT_WATCH, sp_zero_s(sp_str_t));
    } break;
    case ACT_WATCH_TOGGLE: {
      if (action.watch.index >= sp_da_size(dbg->watches)) break;
      wid_t id = dbg->watches[action.watch.index].id;
      dbg_watch_mode_t* mode = sp_ht_getp(dbg->watch_modes, id);
      if (mode) {
        *mode = (*mode == DBG_WATCH_RAW) ? DBG_WATCH_AUTO : DBG_WATCH_RAW;
      }
      else {
        sp_ht_insert(dbg->watch_modes, id, DBG_WATCH_RAW);
      }
      dbg->watch_dirty = true;
      dbg_watch_window(dbg, dbg->watch_first, dbg->watch_count);
    } break;
    case ACT_WATCH_EXPAND: {
      dbg_watch_expand_toggle(dbg, action.watch.index);
    } break;
    case ACT_WATCH_VIZ: {
      if (action.watch.index >= sp_da_size(dbg->watches)) break;
      dbg->viz_target = dbg->watches[action.watch.index].id;
      pick_open(&dbg->pick);
      dbg_pick_vizs(dbg);
    } break;
    case ACT_EDIT_TEXT: {
      if (!dbg->edit.open) break;
      sp_da_push(dbg->edit.text, action.ch);
      if (dbg->edit.target == DBG_EDIT_SEARCH) {
        dbg_search_update(dbg);
      }
    } break;
    case ACT_EDIT_BACKSPACE: {
      if (!dbg->edit.open) break;
      if (!sp_da_empty(dbg->edit.text)) {
        sp_da_pop(dbg->edit.text);
      }
      if (dbg->edit.target == DBG_EDIT_SEARCH) {
        dbg_search_update(dbg);
      }
    } break;
    case ACT_EDIT_CONFIRM: {
      if (!dbg->edit.open) break;
      sp_str_t text = {
        .data = dbg->edit.text,
        .len = (u32)sp_da_size(dbg->edit.text),
      };
      switch (dbg->edit.target) {
        case DBG_EDIT_ARGS: {
          dbg->args = sp_str_copy(dbg->mem, text);
        } break;
        case DBG_EDIT_WATCH: {
          if (!sp_str_empty(text)) {
            dbg_watch_expr_add(dbg, sp_str_copy(dbg->mem, text));
            // The expression lands at the tail; put the cursor on it so the
            // window slides to show the row that was just added.
            if (dbg->watch_total) {
              dbg->watch_cursor = dbg->watch_total - 1;
              dbg_watch_follow(dbg);
            }
          }
        } break;
        case DBG_EDIT_SEARCH: {
          if (!sp_str_empty(text)) {
            dbg->search = sp_str_copy(dbg->mem, text);
          }
          else {
            dbg_cursor_t match = sp_zero;
            if (dbg_search_forward(dbg, dbg->search, dbg->search_origin, &match)) {
              dbg_search_jump(dbg, match);
            }
          }
        } break;
      }
      dbg->edit.open = false;
    } break;
    case ACT_EDIT_CANCEL: {
      if (dbg->edit.open && dbg->edit.target == DBG_EDIT_SEARCH) {
        dbg_search_restore(dbg);
      }
      dbg->edit.open = false;
    } break;
    case ACT_PICK_FILES: {
      pick_open(&dbg->pick);
      sp_da_for(dbg->files, it) {
        pick_add(&dbg->pick, (pick_entry_t) {
          .label = dbg->files[it].name,
          .preview = dbg->files[it].text,
          .data = dbg_pick_data(DBG_PICK_FILE, (u32)it),
        });
      }
    } break;
    case ACT_PICK_PATHS: {
      pick_open(&dbg->pick);
      dbg_scan(dbg, false);
    } break;
    case ACT_PICK_BINARIES: {
      pick_open(&dbg->pick);
      dbg_scan(dbg, true);
    } break;
    case ACT_PICK_PROJECTS: {
      pick_open(&dbg->pick);
      proj_list(dbg);
    } break;
    case ACT_PICK_NEXT: {
      pick_next(&dbg->pick);
    } break;
    case ACT_PICK_PREV: {
      pick_prev(&dbg->pick);
    } break;
    case ACT_PICK_TEXT: {
      pick_text(&dbg->pick, action.ch);
    } break;
    case ACT_PICK_BACKSPACE: {
      pick_backspace(&dbg->pick);
    } break;
    case ACT_PICK_CONFIRM: {
      pick_entry_t* entry = pick_selected(&dbg->pick);
      if (!entry) break;
      switch (dbg_pick_kind(entry->data)) {
        case DBG_PICK_FILE: {
          dbg_open_file(dbg, dbg_pick_index(entry->data));
        } break;
        case DBG_PICK_PATH: {
          dbg_open_path(dbg, dbg->index[0].paths[dbg_pick_index(entry->data)]);
        } break;
        case DBG_PICK_BINARY: {
          dbg_set_binary(dbg, dbg_full_path(dbg, dbg->mem, dbg->index[1].paths[dbg_pick_index(entry->data)]));
        } break;
        case DBG_PICK_PROJECT: {
          dbg_set_binary(dbg, dbg->projects[dbg_pick_index(entry->data)]);
        } break;
        case DBG_PICK_VIZ: {
          dbg_watch_set_viz(dbg, dbg->viz_target, entry->label);
        } break;
      }
      dbg->pick_scan = -1;
      pick_close(&dbg->pick);
    } break;
    case ACT_PICK_CANCEL: {
      dbg->pick_scan = -1;
      pick_close(&dbg->pick);
    } break;
  }

  pick_refresh(&dbg->pick);

  u32 num_bps = (u32)sp_da_size(dbg->breakpoints);
  if (dbg->bp_cursor >= num_bps) {
    dbg->bp_cursor = num_bps ? num_bps - 1 : 0;
  }

  if (action.kind != ACT_NONE) {
    proj_sync(dbg);
  }
}

void dbg_open_file(dbg_t* dbg, u32 file) {
  if (file >= sp_da_size(dbg->files)) return;
  dbg->active_file = file;
  dbg->cursor = sp_zero_s(dbg_cursor_t);
  dbg->scroll = 0;
}

void dbg_close_file(dbg_t* dbg, u32 file) {
  if (file >= sp_da_size(dbg->files)) return;

  u64 it = sp_da_size(dbg->breakpoints);
  while (it--) {
    dbg_breakpoint_t* bp = &dbg->breakpoints[it];
    if (bp->file == file) {
      if (dbg->bk && bp->id) {
        bk_bp_remove(dbg->bk, bp->id);
      }
      u64 remaining = sp_da_size(dbg->breakpoints) - it - 1;
      sp_mem_move(bp, bp + 1, remaining * sizeof(dbg_breakpoint_t));
      sp_da_pop(dbg->breakpoints);
    }
    else if (bp->file > file) {
      bp->file--;
    }
  }

  dbg_file_t* slot = &dbg->files[file];
  u64 remaining = sp_da_size(dbg->files) - file - 1;
  sp_mem_move(slot, slot + 1, remaining * sizeof(dbg_file_t));
  sp_da_pop(dbg->files);

  if (dbg->current_line) {
    if (dbg->current_file == file) {
      dbg->current_line = 0;
    }
    else if (dbg->current_file > file) {
      dbg->current_file--;
    }
  }

  u32 num_files = (u32)sp_da_size(dbg->files);
  if (dbg->active_file > file) {
    dbg->active_file--;
  }
  else if (dbg->active_file == file) {
    dbg->active_file = 0;
    dbg->cursor = sp_zero_s(dbg_cursor_t);
    dbg->scroll = 0;
    if (num_files) {
      dbg_open_file(dbg, sp_min(file, num_files - 1));
    }
  }
}

void dbg_set_binary(dbg_t* dbg, sp_str_t path) {
  if (dbg->bk) {
    bk_kill(dbg->bk);
  }
  sp_da_clear(dbg->breakpoints);
  dbg_watch_reset(dbg);
  dbg_frames_reset(dbg);
  sp_da_clear(dbg->exprs);
  dbg->args = sp_zero_s(sp_str_t);
  dbg->current_line = 0;
  dbg->binary = path;
  dbg->loaded_binary = sp_zero_s(sp_str_t);
  proj_restore(dbg);
}

u32 dbg_line_len(dbg_t* dbg, u32 line) {
  dbg_file_t* file = dbg_active_file(dbg);
  if (!file) return 0;
  if (line >= sp_da_size(file->hl.lines)) return 0;
  return file->hl.lines[line].text.len;
}

static u32 dbg_bk_bp_add(dbg_t* dbg, dbg_breakpoint_t* bp) {
  if (!dbg->bk) return 0;

  sp_mem_arena_marker_t marker = sp_mem_begin_scratch();
  u32 id = bk_bp_add(dbg->bk, sp_str_to_cstr(sp_mem_get_scratch(), dbg->files[bp->file].path), bp->line);
  sp_mem_end_scratch(marker);

  if (id && !bp->active) {
    bk_bp_enable(dbg->bk, id, false);
  }
  return id;
}

void dbg_toggle_breakpoint(dbg_t* dbg, u32 file, u32 line) {
  sp_da_for(dbg->breakpoints, it) {
    dbg_breakpoint_t* bp = &dbg->breakpoints[it];
    if (bp->file == file && bp->line == line) {
      if (dbg->bk && bp->id) {
        bk_bp_remove(dbg->bk, bp->id);
      }
      u64 remaining = sp_da_size(dbg->breakpoints) - it - 1;
      sp_mem_move(bp, bp + 1, remaining * sizeof(dbg_breakpoint_t));
      sp_da_pop(dbg->breakpoints);
      return;
    }
  }
  dbg_breakpoint_t bp = {
    .active = true,
    .file = file,
    .line = line,
  };
  bp.id = dbg_bk_bp_add(dbg, &bp);
  sp_da_push(dbg->breakpoints, bp);
}

void dbg_breakpoint_set_active(dbg_t* dbg, u32 index, bool active) {
  if (index >= sp_da_size(dbg->breakpoints)) return;
  dbg_breakpoint_t* bp = &dbg->breakpoints[index];
  bp->active = active;
  if (dbg->bk && bp->id) {
    bk_bp_enable(dbg->bk, bp->id, active);
  }
}

static void dbg_launch(dbg_t* dbg) {
  if (!dbg->bk) {
    dbg->bk = bk_new();
    if (!dbg->bk) {
      sp_log_err("could not create debugger");
      return;
    }
  }

  bk_state_t state = bk_state(dbg->bk);
  if (state == BK_STATE_RUNNING || state == BK_STATE_STOPPED) {
    bk_kill(dbg->bk);
  }

  if (!sp_str_equal(dbg->loaded_binary, dbg->binary)) {
    sp_mem_arena_marker_t marker = sp_mem_begin_scratch();
    bool loaded = bk_load(dbg->bk, sp_str_to_cstr(sp_mem_get_scratch(), dbg->binary));
    sp_mem_end_scratch(marker);

    if (!loaded) {
      sp_log_err("could not load {}", sp_fmt_str(dbg->binary));
      return;
    }
    dbg->loaded_binary = dbg->binary;
    sp_da_for(dbg->breakpoints, it) {
      dbg->breakpoints[it].id = 0;
    }
  }

  sp_da_for(dbg->breakpoints, it) {
    dbg_breakpoint_t* bp = &dbg->breakpoints[it];
    if (!bp->id) {
      bp->id = dbg_bk_bp_add(dbg, bp);
    }
  }

  sp_mem_arena_marker_t marker = sp_mem_begin_scratch();
  sp_mem_t scratch = sp_mem_get_scratch();

  sp_da(sp_str_t) parts = sp_str_split_c8(scratch, dbg->args, ' ');
  const c8** argv = sp_alloc_n(scratch, const c8*, sp_da_size(parts) + 1);
  u32 num_args = 0;
  sp_da_for(parts, it) {
    if (sp_str_empty(parts[it])) continue;
    argv[num_args++] = sp_str_to_cstr(scratch, parts[it]);
  }
  argv[num_args] = SP_NULLPTR;

  const c8* cwd = sp_str_empty(dbg->root) ? SP_NULLPTR : sp_str_to_cstr(scratch, dbg->root);
  bool launched = bk_launch(dbg->bk, argv, cwd);
  sp_mem_end_scratch(marker);

  if (!launched) {
    sp_log_err("could not launch {}", sp_fmt_str(dbg->binary));
    return;
  }
  dbg->current_line = 0;
  dbg_watch_reset(dbg);
  dbg_frames_reset(dbg);
  series_clear(dbg->series);
}

void dbg_run(dbg_t* dbg) {
  dbg->pending_run = true;
}

dbg_run_state_t dbg_run_state(dbg_t* dbg) {
  if (dbg->pending_run) return DBG_RUN_LAUNCHING;
  if (!dbg->bk) return DBG_RUN_IDLE;
  switch (bk_state(dbg->bk)) {
    case BK_STATE_IDLE:    return DBG_RUN_IDLE;
    case BK_STATE_LOADED:  return DBG_RUN_IDLE;
    case BK_STATE_RUNNING: return DBG_RUN_RUNNING;
    case BK_STATE_STOPPED: return DBG_RUN_STOPPED;
    case BK_STATE_EXITED:  return DBG_RUN_EXITED;
  }
  return DBG_RUN_IDLE;
}

void dbg_viz_load(dbg_t* dbg, sp_str_t dir) {
  if (!dbg->viz) {
    dbg->viz = viz_new(dbg->mem);
    if (!dbg->viz) return;
  }

  sp_mem_arena_marker_t marker = sp_mem_begin_scratch();
  sp_fs_for(sp_mem_get_scratch(), dir, it) {
    if (it.entry.kind != SP_FS_KIND_FILE) continue;
    if (!sp_str_equal_cstr(sp_fs_get_ext(it.entry.name), "wasm")) continue;
    viz_load(dbg->viz, it.entry.path);
  }
  sp_mem_end_scratch(marker);
}

static bool dbg_watch_raw(dbg_t* dbg, wid_t id) {
  dbg_watch_mode_t* mode = sp_ht_getp(dbg->watch_modes, id);
  return mode && *mode == DBG_WATCH_RAW;
}

static sp_str_t dbg_watch_value(dbg_t* dbg, wid_t id, bk_val_t val, sp_str_t fallback) {
  if (!dbg_watch_raw(dbg, id)) {
    sp_str_t summary = sp_zero;
    if (viz_summarize(dbg->viz, dbg->bk, val, dbg_watch_viz(dbg, id), dbg->mem, &summary)) {
      return summary;
    }
  }
  return fallback;
}

#define DBG_WATCH_WINDOW_DEFAULT 64

struct dbg_node_t {
  wid_t id;
  sp_str_t name;
  bk_val_t val;
  bool viz;
  u64 index;
  u64 count;
  u64 total;
  sp_da(dbg_node_t*) kids;
};

static u64 dbg_val_rows(dbg_t* dbg, wid_t id, bk_val_t val, bool* viz) {
  bool from_viz = false;
  u64 count = 0;
  if (val && viz_expand(dbg->viz, dbg->bk, val, dbg_watch_viz(dbg, id), &count)) {
    from_viz = true;
  }
  else if (val) {
    count = bk_val_num_children(dbg->bk, val);
  }
  if (viz) *viz = from_viz;
  return count;
}

static wid_t dbg_child_wid(dbg_t* dbg, dbg_node_t* node, u64 index, sp_str_t name) {
  wid_kind_t kind = WID_INDEX;
  if (!node->viz && node->val) {
    switch (bk_type_kind(dbg->bk, bk_val_type(dbg->bk, node->val))) {
      case BK_TYPE_STRUCT: kind = WID_MEMBER; break;
      case BK_TYPE_PTR: kind = WID_DEREF; break;
      default: break;
    }
  }
  return wid_child(dbg->wids, node->id, kind, index, name);
}

static bool dbg_wid_child(dbg_t* dbg, dbg_node_t* node, wid_t id, u64* out) {
  if (!node->id) {
    if (wid_parent(dbg->wids, id)) return false;
    sp_da_for(dbg->tops, it) {
      if (dbg->tops[it].id == id) {
        *out = it;
        return true;
      }
    }
    return false;
  }

  if (wid_parent(dbg->wids, id) != node->id) return false;
  *out = wid_index(dbg->wids, id);
  return true;
}

static bk_val_t dbg_node_child(dbg_t* dbg, dbg_node_t* node, u64 index, sp_str_t* name) {
  if (!node->id) {
    if (index >= sp_da_size(dbg->tops)) return 0;
    *name = dbg->tops[index].name;
    return dbg->tops[index].val;
  }
  if (node->viz) {
    viz_row_t row = sp_zero;
    if (viz_expand_rows(dbg->viz, dbg->bk, node->val, dbg_watch_viz(dbg, node->id), index, 1, &row, dbg->mem) != 1) return 0;
    *name = sp_str_empty(row.name) ? sp_fmt(dbg->mem, "[{}]", sp_fmt_uint(index)).value : row.name;
    return row.val;
  }

  bk_val_t val = bk_val_child(dbg->bk, node->val, (u32)index);
  if (!val) return 0;
  *name = sp_str_copy(dbg->mem, sp_cstr_as_str(bk_val_var(dbg->bk, val).name));
  return val;
}

static dbg_node_t* dbg_node_build(dbg_t* dbg, wid_t id, sp_str_t name, bk_val_t val, u64 index) {
  dbg_node_t* node = sp_alloc_type(dbg->mem, dbg_node_t);
  node->id = id;
  node->name = name;
  node->val = val;
  node->index = index;
  node->kids = sp_da_new(dbg->mem, dbg_node_t*);

  if (!id) {
    node->count = sp_da_size(dbg->tops);
  }
  else {
    node->count = dbg_val_rows(dbg, id, val, &node->viz);
  }
  node->total = node->count;

  sp_ht_for_kv(dbg->watch_expands, it) {
    if (!*it.val) continue;
    u64 child = 0;
    if (!dbg_wid_child(dbg, node, *it.key, &child)) continue;
    if (child >= node->count) continue;

    sp_str_t child_name = sp_zero;
    bk_val_t child_val = dbg_node_child(dbg, node, child, &child_name);
    if (!child_val) continue;

    dbg_node_t* kid = dbg_node_build(dbg, *it.key, child_name, child_val, child);
    node->total += kid->total;
    sp_da_push(node->kids, kid);
    for (u32 at = (u32)sp_da_size(node->kids) - 1; at && node->kids[at - 1]->index > kid->index; at--) {
      node->kids[at] = node->kids[at - 1];
      node->kids[at - 1] = kid;
    }
  }
  return node;
}

static void dbg_emit_row(dbg_t* dbg, wid_t id, sp_str_t name, sp_str_t type, sp_str_t fallback, bk_val_t val, u32 depth, bool expanded) {
  dbg_watch_t watch = {
    .id = id,
    .name = name,
    .type = type,
    .value = dbg_watch_value(dbg, id, val, fallback),
    .depth = depth,
    .expandable = dbg_val_rows(dbg, id, val, SP_NULLPTR) > 0,
    .expanded = expanded,
  };
  sp_da_push(dbg->watches, watch);
}

static void dbg_emit_top(dbg_t* dbg, u64 index, bool expanded) {
  dbg_top_t* top = &dbg->tops[index];
  dbg_emit_row(dbg, top->id, top->name, top->type, top->fallback, top->val, 0, expanded);
}

static void dbg_emit_val(dbg_t* dbg, wid_t id, sp_str_t name, bk_val_t val, u32 depth, bool expanded) {
  bk_var_t var = bk_val_var(dbg->bk, val);
  sp_str_t type = sp_str_copy(dbg->mem, sp_cstr_as_str(var.type));
  sp_str_t fallback = sp_str_copy(dbg->mem, sp_cstr_as_str(var.value));
  dbg_emit_row(dbg, id, name, type, fallback, val, depth, expanded);
}

// Emit collapsed children [first, first + count) of node.
static void dbg_emit_span(dbg_t* dbg, dbg_node_t* node, u64 first, u64 count, u32 depth) {
  if (!node->id) {
    sp_for(it, count) {
      dbg_emit_top(dbg, first + it, false);
    }
    return;
  }

  if (node->viz) {
    viz_row_t* rows = sp_alloc_n(dbg->mem, viz_row_t, (u32)count);
    u32 got = viz_expand_rows(dbg->viz, dbg->bk, node->val, dbg_watch_viz(dbg, node->id), first, (u32)count, rows, dbg->mem);
    sp_for(it, got) {
      u64 index = first + it;
      sp_str_t name = sp_str_empty(rows[it].name) ? sp_fmt(dbg->mem, "[{}]", sp_fmt_uint(index)).value : rows[it].name;
      dbg_emit_val(dbg, dbg_child_wid(dbg, node, index, rows[it].name), name, rows[it].val, depth, false);
    }
    return;
  }

  sp_for(it, count) {
    u64 index = first + it;
    sp_str_t name = sp_zero;
    bk_val_t val = dbg_node_child(dbg, node, index, &name);
    if (!val) continue;
    dbg_emit_val(dbg, dbg_child_wid(dbg, node, index, name), name, val, depth, false);
  }
}

// Emit the rows of node's children intersecting [first, opl); the children
// occupy visual rows [base, base + node->total).
static void dbg_emit_window(dbg_t* dbg, dbg_node_t* node, u64 base, u64 first, u64 opl, u32 depth) {
  u64 cursor = base;
  u64 next = 0;
  sp_for(k, sp_da_size(node->kids) + 1) {
    dbg_node_t* kid = k < sp_da_size(node->kids) ? node->kids[k] : SP_NULLPTR;
    u64 bound = kid ? kid->index : node->count;

    u64 run = bound - next;
    if (run) {
      u64 lo = sp_max(cursor, first);
      u64 hi = sp_min(cursor + run, opl);
      if (hi > lo) {
        dbg_emit_span(dbg, node, next + (lo - cursor), hi - lo, depth);
      }
      cursor += run;
    }
    if (!kid) break;

    if (cursor >= first && cursor < opl) {
      if (!node->id) {
        dbg_emit_top(dbg, kid->index, true);
      }
      else {
        dbg_emit_val(dbg, kid->id, kid->name, kid->val, depth, true);
      }
    }
    cursor++;

    if (kid->total && cursor < opl && cursor + kid->total > first) {
      dbg_emit_window(dbg, kid, cursor, first, opl, depth + 1);
    }
    cursor += kid->total;
    next = bound + 1;
  }
}

void dbg_watch_window(dbg_t* dbg, u64 first, u32 count) {
  if (!dbg->bk || bk_state(dbg->bk) != BK_STATE_STOPPED) return;
  if (!count) count = 1;
  if (!dbg->watch_dirty && dbg->watch_root && first == dbg->watch_first && count == dbg->watch_count) return;

  if (dbg->watch_dirty || !dbg->watch_root) {
    dbg->watch_root = dbg_node_build(dbg, 0, sp_str_lit(""), 0, 0);
  }

  u64 total = dbg->watch_root->total;
  if (first >= total) {
    first = total > count ? total - count : 0;
  }
  if (dbg->watch_cursor > total) {
    dbg->watch_cursor = total;
  }

  sp_da_clear(dbg->watches);
  dbg_emit_window(dbg, dbg->watch_root, 0, first, first + count, 0);
  dbg->watch_first = first;
  dbg->watch_count = count;
  dbg->watch_total = total;
  dbg->watch_dirty = false;
}

static void dbg_watch_reset(dbg_t* dbg) {
  sp_da_clear(dbg->watches);
  sp_da_clear(dbg->tops);
  dbg->watch_root = SP_NULLPTR;
  dbg->watch_total = 0;
  dbg->watch_cursor = 0;
  dbg->watch_first = 0;
  dbg->watch_dirty = true;
}

#define DBG_SAMPLE_MAX_DEPTH 3
#define DBG_SAMPLE_MAX_CHILDREN 16

static void dbg_sample_val(dbg_t* dbg, wid_t id, bk_val_t val, u32 depth) {
  if (!id || !val) return;

  bk_num_t num = bk_val_num(dbg->bk, val);
  if (num.kind != BK_NUM_NONE) {
    series_push(dbg->series, id, num);
    return;
  }

  if (depth >= DBG_SAMPLE_MAX_DEPTH) return;
  bk_type_kind_t kind = bk_type_kind(dbg->bk, bk_val_type(dbg->bk, val));
  if (kind != BK_TYPE_STRUCT && kind != BK_TYPE_ARRAY) return;

  u32 count = sp_min(bk_val_num_children(dbg->bk, val), DBG_SAMPLE_MAX_CHILDREN);
  sp_for(it, count) {
    bk_val_t child = bk_val_child(dbg->bk, val, it);
    if (!child) continue;
    wid_kind_t seg = kind == BK_TYPE_STRUCT ? WID_MEMBER : WID_INDEX;
    sp_str_t name = sp_cstr_as_str(bk_val_var(dbg->bk, child).name);
    dbg_sample_val(dbg, wid_child(dbg->wids, id, seg, it, name), child, depth + 1);
  }
}

static void dbg_sample_watches(dbg_t* dbg) {
  series_advance(dbg->series);
  sp_da_for(dbg->tops, it) {
    dbg_sample_val(dbg, dbg->tops[it].id, dbg->tops[it].val, 0);
  }
}

static void dbg_refresh_watches(dbg_t* dbg) {
  sp_da_clear(dbg->tops);

  sp_for(it, bk_num_locals(dbg->bk)) {
    bk_var_t var = bk_local(dbg->bk, it);
    sp_str_t name = sp_str_copy(dbg->mem, sp_cstr_as_str(var.name));
    dbg_top_t top = {
      .id = wid_local(dbg->wids, name),
      .name = name,
      .type = sp_str_copy(dbg->mem, sp_cstr_as_str(var.type)),
      .fallback = sp_str_copy(dbg->mem, sp_cstr_as_str(var.value)),
      .val = bk_local_val(dbg->bk, it),
    };
    sp_da_push(dbg->tops, top);
  }

  sp_da_for(dbg->exprs, it) {
    sp_mem_arena_marker_t marker = sp_mem_begin_scratch();
    bk_val_t val = bk_eval(dbg->bk, sp_str_to_cstr(sp_mem_get_scratch(), dbg->exprs[it]));
    sp_mem_end_scratch(marker);

    dbg_top_t top = {
      .id = wid_expr(dbg->wids, dbg->exprs[it]),
      .name = dbg->exprs[it],
      .type = sp_str_lit(""),
      .fallback = sp_str_lit("<error>"),
      .val = val,
    };
    if (val) {
      bk_var_t var = bk_val_var(dbg->bk, val);
      top.type = sp_str_copy(dbg->mem, sp_cstr_as_str(var.type));
      top.fallback = sp_str_copy(dbg->mem, sp_cstr_as_str(var.value));
    }
    sp_da_push(dbg->tops, top);
  }

  dbg->watch_dirty = true;
  dbg_watch_window(dbg, dbg->watch_first, dbg->watch_count ? dbg->watch_count : DBG_WATCH_WINDOW_DEFAULT);
}

void dbg_watch_set_viz(dbg_t* dbg, wid_t id, sp_str_t viz) {
  if (!id) return;
  sp_str_t* current = sp_ht_getp(dbg->watch_vizs, id);
  if (current) {
    *current = sp_str_copy(dbg->mem, viz);
  }
  else {
    sp_ht_insert(dbg->watch_vizs, id, sp_str_copy(dbg->mem, viz));
  }
  dbg->watch_dirty = true;
  dbg_watch_window(dbg, dbg->watch_first, dbg->watch_count);
}

sp_str_t dbg_watch_viz(dbg_t* dbg, wid_t id) {
  sp_str_t* viz = sp_ht_getp(dbg->watch_vizs, id);
  if (viz) return *viz;

  if (id && !sp_str_ht_empty(dbg->restored_vizs)) {
    sp_str_t display = wid_display(dbg->wids, id);
    sp_str_t* pending = sp_str_ht_get(dbg->restored_vizs, display);
    if (pending) {
      sp_str_t value = *pending;
      sp_ht_insert(dbg->watch_vizs, id, value);
      sp_str_ht_erase(dbg->restored_vizs, display);
      return value;
    }
  }
  return sp_zero_s(sp_str_t);
}

void dbg_pick_vizs(dbg_t* dbg) {
  if (!dbg->viz) return;
  sp_for(it, viz_num_modules(dbg->viz)) {
    pick_add(&dbg->pick, (pick_entry_t) {
      .label = viz_module_name(dbg->viz, it),
      .data = dbg_pick_data(DBG_PICK_VIZ, it),
    });
  }
}

void dbg_watch_expr_add(dbg_t* dbg, sp_str_t expr) {
  sp_da_push(dbg->exprs, expr);
  if (dbg->bk && bk_state(dbg->bk) == BK_STATE_STOPPED) {
    dbg_refresh_watches(dbg);
  }
}

static void dbg_jump_to_stop(dbg_t* dbg) {
  sp_str_t path = sp_cstr_as_str(bk_stop_file(dbg->bk));
  u32 line = bk_stop_line(dbg->bk);

  if (!sp_str_empty(path) && line) {
    bool found = false;
    sp_da_for(dbg->files, it) {
      if (sp_str_equal(dbg->files[it].path, path)) {
        dbg_open_file(dbg, (u32)it);
        found = true;
        break;
      }
    }
    if (!found) {
      dbg_open_path(dbg, sp_str_copy(dbg->mem, path));
    }
    dbg->current_file = dbg->active_file;
    dbg->current_line = line;
    dbg->cursor.line = line - 1;
    dbg->cursor.col = 0;
    dbg_follow_cursor(dbg);
  }
}

static void dbg_frames_reset(dbg_t* dbg) {
  sp_da_clear(dbg->frames);
  dbg->frame_cursor = 0;
  dbg->frame_active = 0;
}

static void dbg_refresh_frames(dbg_t* dbg) {
  dbg_frames_reset(dbg);
  sp_for(it, bk_num_frames(dbg->bk)) {
    dbg_frame_t frame = {
      .function = sp_str_copy(dbg->mem, sp_cstr_as_str(bk_frame_function(dbg->bk, it))),
      .file = sp_str_copy(dbg->mem, sp_cstr_as_str(bk_frame_file(dbg->bk, it))),
      .line = bk_frame_line(dbg->bk, it),
    };
    sp_da_push(dbg->frames, frame);
  }
}

void dbg_frame_select(dbg_t* dbg, u32 index) {
  if (!dbg->bk) return;
  if (!bk_frame_select(dbg->bk, index)) return;
  dbg->frame_active = index;
  dbg_jump_to_stop(dbg);
  dbg_refresh_watches(dbg);
}

static void dbg_on_stop(dbg_t* dbg) {
  dbg_jump_to_stop(dbg);
  dbg_refresh_frames(dbg);
  dbg_refresh_watches(dbg);
  dbg_sample_watches(dbg);

  sp_da_for(dbg->breakpoints, it) {
    dbg_breakpoint_t* bp = &dbg->breakpoints[it];
    if (bp->id) {
      bp->hit_count = bk_bp_hits(dbg->bk, bp->id);
    }
  }

  proj_sync(dbg);
}

void dbg_poll(dbg_t* dbg) {
  dbg_index_drain(dbg, false);
  dbg_index_drain(dbg, true);

  if (dbg->pending_run) {
    dbg->pending_run = false;
    dbg_launch(dbg);
  }
  if (!dbg->bk) return;

  bk_state_t before = bk_state(dbg->bk);
  bool stopped = bk_poll(dbg->bk);
  if (stopped) {
    dbg_on_stop(dbg);
  }
  else if (bk_state(dbg->bk) == BK_STATE_EXITED && before != BK_STATE_EXITED) {
    dbg->current_line = 0;
    dbg_watch_reset(dbg);
    dbg_frames_reset(dbg);
  }
}
