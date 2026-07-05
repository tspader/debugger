#include "dbg.h"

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

static void dbg_add_file(dbg_t* dbg, sp_str_t name, const c8* source) {
  sp_str_t text = sp_cstr_as_str(source);
  dbg_file_t file = {
    .name = name,
    .text = text,
    .hl = hl_highlight(&dbg->hl, dbg->mem, text),
  };
  sp_da_push(dbg->files, file);
}

static void dbg_add_watch(dbg_t* dbg, sp_str_t name, sp_str_t type, sp_str_t value) {
  dbg_watch_t watch = {
    .name = name,
    .type = type,
    .value = value,
  };
  sp_da_push(dbg->watches, watch);
}

void dbg_init(dbg_t* dbg, sp_mem_t mem, sp_intern_t* intern) {
  dbg->mem = mem;
  dbg->intern = intern;
  hl_init(&dbg->hl, mem, intern);
  dbg->files = sp_da_new(mem, dbg_file_t);
  dbg->watches = sp_da_new(mem, dbg_watch_t);
  dbg->breakpoints = sp_da_new(mem, dbg_breakpoint_t);
  pick_init(&dbg->pick, mem);

  dbg_add_file(dbg, sp_str_lit("socket.c"), dbg_source_socket);
  dbg_add_file(dbg, sp_str_lit("proto.c"), dbg_source_proto);
  dbg_add_file(dbg, sp_str_lit("main.c"), dbg_source_main);

  dbg->active_file = 0;
  dbg->current_file = 0;
  dbg->current_line = 37;

  dbg_add_watch(dbg, sp_str_lit("addr"), sp_str_lit("sp_sys_ipv4_t"), sp_str_lit("{ .octets = { 127, 0, 0, 1 }, .port = 52428 }"));
  dbg_add_watch(dbg, sp_str_lit("dial"), sp_str_lit("sp_sys_ipv4_t"), sp_str_lit("{ .octets = { 127, 0, 0, 1 }, .port = 52428 }"));
  dbg_add_watch(dbg, sp_str_lit("listener"), sp_str_lit("sp_sys_socket_t"), sp_str_lit("-3689348814741910324"));
  dbg_add_watch(dbg, sp_str_lit("client"), sp_str_lit("sp_sys_socket_t"), sp_str_lit("-3689348814741910324"));
  dbg_add_watch(dbg, sp_str_lit("port"), sp_str_lit("u16"), sp_str_lit("52428"));
  dbg_add_watch(dbg, sp_str_lit("utest_result"), sp_str_lit("s32*"), sp_str_lit("0x000000c84eafeac4 {0}"));

  sp_da_push(dbg->breakpoints, ((dbg_breakpoint_t) {
    .active = true,
    .file = 0,
    .line = 37,
    .hit_count = 1,
  }));
  sp_da_push(dbg->breakpoints, ((dbg_breakpoint_t) {
    .active = true,
    .file = 0,
    .line = 18,
    .condition = sp_str_lit("port != 0"),
    .hit_count = 3,
  }));
  sp_da_push(dbg->breakpoints, ((dbg_breakpoint_t) {
    .active = false,
    .file = 1,
    .line = 8,
    .condition = sp_str_lit("frame->len > PROTO_MAX_FRAME"),
  }));
}

dbg_file_t* dbg_active_file(dbg_t* dbg) {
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

static u32 dbg_num_lines(dbg_t* dbg) {
  return (u32)sp_da_size(dbg_active_file(dbg)->hl.lines);
}

static void dbg_follow_cursor(dbg_t* dbg) {
  if (!dbg->view_lines) return;
  if (dbg->cursor.line < dbg->scroll) {
    dbg->scroll = dbg->cursor.line;
  }
  else if (dbg->cursor.line >= dbg->scroll + dbg->view_lines) {
    dbg->scroll = dbg->cursor.line - dbg->view_lines + 1;
  }
}

void dbg_apply(dbg_t* dbg, act_t action) {
  switch (action.kind) {
    case ACT_NONE: {
    } break;
    case ACT_CURSOR_MOVE: {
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
    case ACT_SCROLL: {
      u32 num_lines = dbg_num_lines(dbg);
      u32 max_scroll = num_lines ? num_lines - 1 : 0;
      if (dbg->view_lines) {
        max_scroll = num_lines > dbg->view_lines ? num_lines - dbg->view_lines : 0;
      }
      s32 scroll = sp_clamp((s32)dbg->scroll + action.scroll.lines, 0, (s32)max_scroll);
      dbg->scroll = (u32)scroll;
    } break;
    case ACT_PICK_FILES: {
      pick_open(&dbg->pick);
      sp_da_for(dbg->files, it) {
        pick_add(&dbg->pick, (pick_entry_t) {
          .label = dbg->files[it].name,
          .preview = dbg->files[it].text,
          .data = (u64)it,
        });
      }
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
      dbg_open_file(dbg, (u32)entry->data);
      pick_close(&dbg->pick);
    } break;
    case ACT_PICK_CANCEL: {
      pick_close(&dbg->pick);
    } break;
  }
}

void dbg_open_file(dbg_t* dbg, u32 file) {
  if (file >= sp_da_size(dbg->files)) return;
  dbg->active_file = file;
  dbg->cursor = sp_zero_s(dbg_cursor_t);
  dbg->scroll = 0;
}

u32 dbg_line_len(dbg_t* dbg, u32 line) {
  dbg_file_t* file = dbg_active_file(dbg);
  if (line >= sp_da_size(file->hl.lines)) return 0;
  return file->hl.lines[line].text.len;
}

void dbg_toggle_breakpoint(dbg_t* dbg, u32 file, u32 line) {
  sp_da_for(dbg->breakpoints, it) {
    dbg_breakpoint_t* bp = &dbg->breakpoints[it];
    if (bp->file == file && bp->line == line) {
      u64 remaining = sp_da_size(dbg->breakpoints) - it - 1;
      sp_mem_move(bp, bp + 1, remaining * sizeof(dbg_breakpoint_t));
      sp_da_pop(dbg->breakpoints);
      return;
    }
  }
  sp_da_push(dbg->breakpoints, ((dbg_breakpoint_t) {
    .active = true,
    .file = file,
    .line = line,
  }));
}
