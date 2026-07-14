import { dlopen, FFIType, type Pointer } from "bun:ffi"
import { dirname, join } from "node:path"

// Mirrors in_key_code_t in src/input.h.
export const Key = {
  Escape: 256,
  Enter: 257,
  Backspace: 258,
  Up: 259,
  Down: 260,
  Tab: 261,
} as const

// Mirrors dbg_panel_t in src/dbg.h.
export const Panel = {
  Source: 0,
  Session: 1,
  Watches: 2,
  Stack: 3,
  Breakpoints: 4,
} as const

// Mirrors dbg_edit_target_t in src/dbg.h.
export const EditTarget = {
  Args: 0,
  Watch: 1,
  Search: 2,
} as const

// Mirrors dbg_run_state_t in src/dbg.h.
export const RunState = {
  Idle: 0,
  Launching: 1,
  Running: 2,
  Stopped: 3,
  Exited: 4,
} as const

function libPath(): string {
  if (process.env.DBG_FFI_LIB) return process.env.DBG_FFI_LIB
  const arch = process.arch === "arm64" ? "aarch64" : "x86_64"
  const triple = process.platform === "darwin" ? `${arch}-apple-darwin` : `${arch}-linux-gnu`
  const ext = process.platform === "darwin" ? "dylib" : "so"
  return join(import.meta.dir, "..", "..", ".build", "store", triple, "lib", `libdbgffi.${ext}`)
}

// FFIType.cstring decodes into a JS string eagerly at call return, so every
// read below is copied before the next mutating call can invalidate the C
// side's arena. Switching a return to FFIType.ptr for perf would break that.
const lib = dlopen(libPath(), {
  ffi_new: { args: [FFIType.cstring, FFIType.cstring], returns: FFIType.ptr },
  ffi_viz_load: { args: [FFIType.ptr, FFIType.cstring], returns: FFIType.void },
  ffi_run_state: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_exit_code: { args: [FFIType.ptr], returns: FFIType.i32 },
  ffi_key: { args: [FFIType.ptr, FFIType.u32, FFIType.bool, FFIType.bool], returns: FFIType.void },
  ffi_keys: { args: [FFIType.ptr, FFIType.cstring], returns: FFIType.bool },
  ffi_poll: { args: [FFIType.ptr], returns: FFIType.void },
  ffi_view_lines: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.void },
  ffi_watch_view_lines: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.void },
  ffi_scrolloff: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.void },
  ffi_panel: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_session_cursor: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_num_files: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_active_file: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_file_name: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.cstring },
  ffi_file_path: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.cstring },
  ffi_file_text: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.cstring },
  ffi_cursor_line: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_cursor_col: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_scroll: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_num_breakpoints: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_breakpoint_file: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.u32 },
  ffi_breakpoint_line: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.u32 },
  ffi_breakpoint_active: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.bool },
  ffi_breakpoint_condition: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.cstring },
  ffi_breakpoint_hits: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.u32 },
  ffi_bp_cursor: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_num_frames: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_frame_function: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.cstring },
  ffi_frame_file: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.cstring },
  ffi_frame_line: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.u32 },
  ffi_frame_cursor: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_frame_active: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_num_watches: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_watch_first: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_watch_total: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_watch_cursor: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_watch_name: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.cstring },
  ffi_watch_type: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.cstring },
  ffi_watch_value: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.cstring },
  ffi_watch_depth: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.u32 },
  ffi_watch_expandable: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.bool },
  ffi_watch_expanded: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.bool },
  ffi_pick_open: { args: [FFIType.ptr], returns: FFIType.bool },
  ffi_pick_query: { args: [FFIType.ptr], returns: FFIType.cstring },
  ffi_pick_preview: { args: [FFIType.ptr], returns: FFIType.cstring },
  ffi_pick_num_matches: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_pick_match: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.cstring },
  ffi_pick_cursor: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_edit_open: { args: [FFIType.ptr], returns: FFIType.bool },
  ffi_edit_target: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_edit_text: { args: [FFIType.ptr], returns: FFIType.cstring },
  ffi_search: { args: [FFIType.ptr], returns: FFIType.cstring },
  ffi_binary: { args: [FFIType.ptr], returns: FFIType.cstring },
  ffi_args: { args: [FFIType.ptr], returns: FFIType.cstring },
  ffi_current_file: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_current_line: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_num_projects: { args: [FFIType.ptr], returns: FFIType.u32 },
  ffi_project: { args: [FFIType.ptr, FFIType.u32], returns: FFIType.cstring },
}).symbols

const cstr = (s: string) => Buffer.from(s + "\0")

export const PICK_ROWS = 12

export interface WatchRow {
  name: string
  type: string
  value: string
  depth: number
  expandable: boolean
  expanded: boolean
}

export interface Snapshot {
  files: { name: string; path: string }[]
  activeFile: number
  cursorLine: number // 0-based
  cursorCol: number
  scroll: number
  panel: number
  sessionCursor: number
  breakpoints: { file: number; line: number; active: boolean; condition: string; hits: number }[] // line 1-based
  bpCursor: number
  frames: { function: string; file: string; line: number }[]
  frameCursor: number
  frameActive: number
  watch: {
    first: number
    total: number
    cursor: number // == total addresses the trailing add row
    rows: WatchRow[]
  }
  pick: {
    open: boolean
    query: string
    cursor: number
    total: number
    start: number
    rows: { index: number; label: string }[]
    preview: string
  }
  edit: { open: boolean; target: number; text: string }
  search: string
  binary: string
  args: string
  currentFile: number
  currentLine: number // 1-based, 0 = none
  runState: number
  exitCode: number
  projects: string[]
}

export class Dbg {
  private handle: Pointer

  constructor(root: string, state = "") {
    const handle = lib.ffi_new(cstr(root), cstr(state))
    if (!handle) throw new Error("ffi_new failed")
    this.handle = handle
    lib.ffi_viz_load(handle, cstr(join(dirname(libPath()), "..", "viz")))
  }

  key(code: number, ctrl = false, alt = false) {
    lib.ffi_key(this.handle, code, ctrl, alt)
  }

  keys(script: string): boolean {
    return lib.ffi_keys(this.handle, cstr(script))
  }

  poll() {
    lib.ffi_poll(this.handle)
  }

  viewLines(lines: number) {
    lib.ffi_view_lines(this.handle, lines)
  }

  watchViewLines(lines: number) {
    lib.ffi_watch_view_lines(this.handle, lines)
  }

  scrolloff(lines: number) {
    lib.ffi_scrolloff(this.handle, lines)
  }

  fileText(file: number): string {
    return lib.ffi_file_text(this.handle, file).toString()
  }

  snapshot(): Snapshot {
    const h = this.handle
    const files = []
    for (let it = 0; it < lib.ffi_num_files(h); it++) {
      files.push({ name: lib.ffi_file_name(h, it).toString(), path: lib.ffi_file_path(h, it).toString() })
    }

    const breakpoints = []
    for (let it = 0; it < lib.ffi_num_breakpoints(h); it++) {
      breakpoints.push({
        file: lib.ffi_breakpoint_file(h, it),
        line: lib.ffi_breakpoint_line(h, it),
        active: lib.ffi_breakpoint_active(h, it),
        condition: lib.ffi_breakpoint_condition(h, it).toString(),
        hits: lib.ffi_breakpoint_hits(h, it),
      })
    }

    const frames = []
    for (let it = 0; it < lib.ffi_num_frames(h); it++) {
      frames.push({
        function: lib.ffi_frame_function(h, it).toString(),
        file: lib.ffi_frame_file(h, it).toString(),
        line: lib.ffi_frame_line(h, it),
      })
    }

    const watchRows: WatchRow[] = []
    for (let it = 0; it < lib.ffi_num_watches(h); it++) {
      watchRows.push({
        name: lib.ffi_watch_name(h, it).toString(),
        type: lib.ffi_watch_type(h, it).toString(),
        value: lib.ffi_watch_value(h, it).toString(),
        depth: lib.ffi_watch_depth(h, it),
        expandable: lib.ffi_watch_expandable(h, it),
        expanded: lib.ffi_watch_expanded(h, it),
      })
    }

    // Mirror ui_pick_list: a PICK_ROWS window ending at the best match,
    // pulled back to keep the cursor visible.
    const open = lib.ffi_pick_open(h)
    const total = open ? lib.ffi_pick_num_matches(h) : 0
    const cursor = open ? lib.ffi_pick_cursor(h) : 0
    let start = total > PICK_ROWS ? total - PICK_ROWS : 0
    if (cursor < start) start = cursor
    const end = Math.min(start + PICK_ROWS, total)
    const rows = []
    for (let it = start; it < end; it++) {
      rows.push({ index: it, label: lib.ffi_pick_match(h, it).toString() })
    }

    const projects = []
    for (let it = 0; it < lib.ffi_num_projects(h); it++) {
      projects.push(lib.ffi_project(h, it).toString())
    }

    return {
      files,
      activeFile: lib.ffi_active_file(h),
      cursorLine: lib.ffi_cursor_line(h),
      cursorCol: lib.ffi_cursor_col(h),
      scroll: lib.ffi_scroll(h),
      panel: lib.ffi_panel(h),
      sessionCursor: lib.ffi_session_cursor(h),
      breakpoints,
      bpCursor: lib.ffi_bp_cursor(h),
      frames,
      frameCursor: lib.ffi_frame_cursor(h),
      frameActive: lib.ffi_frame_active(h),
      watch: {
        first: lib.ffi_watch_first(h),
        total: lib.ffi_watch_total(h),
        cursor: lib.ffi_watch_cursor(h),
        rows: watchRows,
      },
      pick: {
        open,
        query: open ? lib.ffi_pick_query(h).toString() : "",
        cursor,
        total,
        start,
        rows,
        preview: open ? lib.ffi_pick_preview(h).toString() : "",
      },
      edit: {
        open: lib.ffi_edit_open(h),
        target: lib.ffi_edit_target(h),
        text: lib.ffi_edit_text(h).toString(),
      },
      search: lib.ffi_search(h).toString(),
      binary: lib.ffi_binary(h).toString(),
      args: lib.ffi_args(h).toString(),
      currentFile: lib.ffi_current_file(h),
      currentLine: lib.ffi_current_line(h),
      runState: lib.ffi_run_state(h),
      exitCode: lib.ffi_exit_code(h),
      projects,
    }
  }
}
