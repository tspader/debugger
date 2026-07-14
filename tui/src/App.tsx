import { createEffect, createMemo, For, onCleanup, onMount, Show } from "solid-js"
import { createStore, reconcile } from "solid-js/store"
import { useKeyboard, useTerminalDimensions } from "@opentui/solid"
import { TextAttributes } from "@opentui/core"
import type {
  BoxRenderable,
  CodeRenderable,
  LineNumberRenderable,
  ScrollBoxRenderable,
  KeyEvent,
  TextBuffer,
} from "@opentui/core"
import { Dbg, EditTarget, Panel, RunState, type Snapshot } from "./ffi"
import { translateKey } from "./keys"
import { theme, syntaxStyle, searchStyle } from "./theme"

export interface AppProps {
  dbg: Dbg
  root: string
  script?: string
}

export function App(props: AppProps) {
  const dbg = props.dbg
  const dimensions = useTerminalDimensions()
  const [state, setState] = createStore<Snapshot>(dbg.snapshot())

  let source: ScrollBoxRenderable | undefined
  let editor: BoxRenderable | undefined
  let watchRows: BoxRenderable | undefined

  const refresh = () => setState(reconcile(dbg.snapshot()))

  // Viewport heights are the core's view_lines/watch_view; read the computed
  // layout heights rather than guessing from terminal dimensions. While the
  // welcome screen shows there is no scrollbox to measure, so fall back to
  // the editor column (minus the tab bar) — a key may be about to open the
  // first file and its follow-cursor needs view_lines set.
  const syncViewLines = () => {
    const lines = source?.height ?? (editor ? editor.height - 1 : 0)
    if (lines > 0) dbg.viewLines(lines)
    if (watchRows && watchRows.height > 0) dbg.watchViewLines(watchRows.height)
  }

  useKeyboard((ev: KeyEvent) => {
    const key = translateKey(ev)
    if (!key) return
    syncViewLines()
    dbg.key(key.code, key.ctrl, key.alt)
    refresh()
  })

  const poll = setInterval(() => {
    syncViewLines()
    dbg.poll()
    refresh()
    // The scroll effect only reruns when the core's scroll changes, so a
    // scrollTo clamped against not-yet-measured content (e.g. a script that
    // jumps right after opening a file) would stick; correct any drift here.
    if (source && source.scrollTop !== state.scroll) {
      source.scrollTo({ x: 0, y: state.scroll })
    }
  }, 50)
  onCleanup(() => clearInterval(poll))

  onMount(() => {
    if (!props.script) return
    // Feed after the first layout pass so view_lines is set and
    // follow-cursor behaves like the interactive path.
    const timer = setTimeout(() => {
      syncViewLines()
      if (!dbg.keys(props.script!)) console.error(`bad script: ${props.script}`)
      refresh()
    }, 250)
    onCleanup(() => clearTimeout(timer))
  })

  const fileText = createMemo(() => {
    const file = state.files[state.activeFile]
    if (!file) return ""
    // Track the path leaf: reconcile keeps slot identity when files shift,
    // so the file object alone would go stale after a close.
    file.path
    return dbg.fileText(state.activeFile)
  })

  const display = (path: string) => {
    const prefix = props.root.replace(/\/+$/, "") + "/"
    return path.startsWith(prefix) ? path.slice(prefix.length) : path
  }

  return (
    <box
      width={dimensions().width}
      height={dimensions().height}
      flexDirection="column"
      backgroundColor={theme.bg.app}
    >
      <box flexDirection="row" flexGrow={1}>
        <box ref={(r: BoxRenderable) => (editor = r)} flexDirection="column" flexGrow={1}>
          <Show
            when={state.files.length > 0}
            fallback={<Welcome state={state} />}
          >
            <TabBar state={state} />
            <Source state={state} text={fileText()} scrollRef={(r) => (source = r)} />
          </Show>
        </box>
        <Sidebar state={state} display={display} watchRowsRef={(r) => (watchRows = r)} />
      </box>
      <StatusBar state={state} display={display} />
      <Show when={state.pick.open}>
        <PickModal state={state} />
      </Show>
    </box>
  )
}

function TabBar(props: { state: Snapshot }) {
  return (
    <box height={1} flexDirection="row" flexShrink={0} paddingLeft={1}>
      <For each={props.state.files}>
        {(file, index) => {
          const active = () => index() === props.state.activeFile
          return (
            <text
              fg={active() ? theme.fg.strong : theme.fg.muted}
              bg={active() ? theme.bg.element : undefined}
              attributes={active() ? TextAttributes.BOLD : TextAttributes.NONE}
            >
              {` ${file.name} `}
            </text>
          )
        }}
      </For>
    </box>
  )
}

function Welcome(props: { state: Snapshot }) {
  return (
    <box flexGrow={1} flexDirection="column" alignItems="center" justifyContent="center">
      <text fg={theme.accent} attributes={TextAttributes.BOLD}>
        dbg
      </text>
      <box height={1} />
      <Show when={props.state.projects.length > 0}>
        <box flexDirection="column" alignItems="flex-start">
          <For each={props.state.projects}>
            {(project) => <text fg={theme.fg.muted}>{project}</text>}
          </For>
        </box>
        <box height={1} />
      </Show>
      <box flexDirection="row">
        <text fg={theme.accent}>space f o</text>
        <text fg={theme.fg.muted}>{"        Open executable"}</text>
      </box>
    </box>
  )
}

const SEARCH_HIGHLIGHT_CAP = 1000
const SEARCH_HIGHLIGHT_REF = 1
const SYNTAX_MAX_BYTES = 128 * 1024

const codeBuffer = (code: CodeRenderable) => (code as unknown as { textBuffer: TextBuffer }).textBuffer

const searchStyleId = (buffer: TextBuffer) => {
  const style = buffer.getSyntaxStyle()
  if (!style) return null
  return style.resolveStyleId("search") ?? style.registerStyle("search", searchStyle)
}

function Source(props: {
  state: Snapshot
  text: string
  scrollRef: (r: ScrollBoxRenderable | undefined) => void
}) {
  let scroll: ScrollBoxRenderable | undefined
  let gutter: LineNumberRenderable | undefined
  let code: CodeRenderable | undefined

  onCleanup(() => props.scrollRef(undefined))

  const searchQuery = () => {
    const edit = props.state.edit
    if (edit.open && edit.target === EditTarget.Search) return edit.text
    return props.state.search
  }

  const applySearchHighlights = () => {
    if (!code) return
    const buffer = codeBuffer(code)
    const query = searchQuery()
    buffer.removeHighlightsByRef(SEARCH_HIGHLIGHT_REF)
    const styleId = searchStyleId(buffer)
    if (query && styleId !== null) {
      let count = 0
      const lines = props.text.split("\n")
      for (let lineIdx = 0; lineIdx < lines.length && count < SEARCH_HIGHLIGHT_CAP; lineIdx++) {
        let at = lines[lineIdx].indexOf(query)
        while (at >= 0 && count < SEARCH_HIGHLIGHT_CAP) {
          buffer.addHighlight(lineIdx, {
            start: at,
            end: at + query.length,
            styleId,
            priority: 100,
            hlRef: SEARCH_HIGHLIGHT_REF,
          })
          count++
          at = lines[lineIdx].indexOf(query, at + query.length)
        }
      }
    }
    code.requestRender()
  }

  createEffect(() => {
    searchQuery()
    props.text
    applySearchHighlights()
  })

  const reapplyAfterPipeline = () => {
    code?.highlightingDone?.then(() => applySearchHighlights())
    return undefined
  }

  createEffect(() => {
    props.text // re-assert on content swap even when the scroll value is unchanged
    scroll?.scrollTo({ x: 0, y: props.state.scroll })
  })

  // Gutter decorations: breakpoint dots, stop arrow, cursor line highlight.
  createEffect(() => {
    if (!gutter) return

    const signs = new Map()
    for (const bp of props.state.breakpoints) {
      if (bp.file !== props.state.activeFile) continue
      signs.set(bp.line - 1, { before: "●", beforeColor: bp.active ? theme.danger : theme.fg.muted })
    }
    const stopped = props.state.currentLine > 0 && props.state.currentFile === props.state.activeFile
    if (stopped) {
      const sign = signs.get(props.state.currentLine - 1) ?? {}
      signs.set(props.state.currentLine - 1, { ...sign, after: "▶", afterColor: theme.current.arrow })
    }
    // The gutter widens by the max sign width in each column; pin a blank
    // sign on line 0 so the layout doesn't shift when the first real sign
    // (breakpoint dot / stop arrow) appears.
    const base = signs.get(0) ?? {}
    signs.set(0, { before: " ", after: " ", ...base })
    gutter.setLineSigns(signs)

    const colors = new Map()
    colors.set(props.state.cursorLine, { gutter: theme.cursorLine, content: theme.cursorLine })
    if (stopped) {
      colors.set(props.state.currentLine - 1, { gutter: theme.current.line, content: theme.current.line })
    }
    gutter.setLineColors(colors)
  })

  return (
    <scrollbox
      ref={(r: ScrollBoxRenderable) => {
        scroll = r
        props.scrollRef(r)
        // ScrollBox re-clamps its position against every content
        // remeasure (async highlight passes shrink it transiently), so
        // re-assert the core's scroll right after each content resize.
        r.content.on("resize", () => r.scrollTo({ x: 0, y: props.state.scroll }))
      }}
      flexGrow={1}
      focusable={false}
      scrollbarOptions={{ visible: false }}
    >
      <line_number ref={gutter} fg={theme.fg.muted} bg={theme.bg.app} minWidth={5} paddingRight={1}>
        <code
          ref={(r: CodeRenderable) => (code = r)}
          content={props.text}
          filetype={props.text.length <= SYNTAX_MAX_BYTES ? "c" : ""}
          syntaxStyle={syntaxStyle}
          fg={theme.fg.code}
          wrapMode="none"
          selectable={false}
          onHighlight={reapplyAfterPipeline}
        />
      </line_number>
    </scrollbox>
  )
}

function PanelHeader(props: { title: string; focused: boolean }) {
  return (
    <box height={1} flexDirection="row" flexShrink={0}>
      <text fg={props.focused ? theme.accent : theme.bar}>{"┃ "}</text>
      <text fg={theme.fg.strong} attributes={TextAttributes.BOLD}>
        {props.title}
      </text>
    </box>
  )
}

function EditInline(props: { text: string }) {
  return <text fg={theme.fg.strong}>{`${props.text}█`}</text>
}

function Sidebar(props: {
  state: Snapshot
  display: (path: string) => string
  watchRowsRef: (r: BoxRenderable) => void
}) {
  const dimensions = useTerminalDimensions()
  const width = () => Math.floor(dimensions().width * 0.34)

  return (
    <box
      width={width()}
      flexDirection="column"
      backgroundColor={theme.bg.panel}
      flexShrink={0}
      paddingTop={1}
      gap={1}
    >
      <Session state={props.state} display={props.display} />
      <Watches state={props.state} rowsRef={props.watchRowsRef} />
      <Stack state={props.state} />
      <Breakpoints state={props.state} />
    </box>
  )
}

function Session(props: { state: Snapshot; display: (path: string) => string }) {
  const focused = () => props.state.panel === Panel.Session
  const rowBg = (row: number) => (focused() && props.state.sessionCursor === row ? theme.bg.element : undefined)
  const argsEditing = () => props.state.edit.open && props.state.edit.target === EditTarget.Args

  return (
    <box flexDirection="column" flexShrink={0}>
      <PanelHeader title="Session" focused={focused()} />
      <box height={1} flexDirection="row" backgroundColor={rowBg(0)} paddingLeft={2}>
        <box width={11} flexShrink={0}>
          <text fg={theme.fg.muted}>Executable</text>
        </box>
        <text fg={theme.fg.primary}>
          {props.state.binary ? props.display(props.state.binary) : "none"}
        </text>
      </box>
      <box height={1} flexDirection="row" backgroundColor={rowBg(1)} paddingLeft={2}>
        <box width={11} flexShrink={0}>
          <text fg={theme.fg.muted}>Arguments</text>
        </box>
        <Show when={argsEditing()} fallback={<text fg={theme.fg.primary}>{props.state.args}</text>}>
          <EditInline text={props.state.edit.text} />
        </Show>
      </box>
    </box>
  )
}

function Watches(props: { state: Snapshot; rowsRef: (r: BoxRenderable) => void }) {
  const focused = () => props.state.panel === Panel.Watches
  const watchEditing = () => props.state.edit.open && props.state.edit.target === EditTarget.Watch
  const addSelected = () => focused() && props.state.watch.cursor >= props.state.watch.total

  return (
    <box flexDirection="column" flexGrow={3} flexBasis={0} overflow="hidden">
      <PanelHeader title="Watch" focused={focused()} />
      <box height={1} flexDirection="row" flexShrink={0} paddingLeft={2}>
        <box width="34%" flexShrink={0} marginRight={1}>
          <text fg={theme.fg.muted}>Name</text>
        </box>
        <box width="26%" flexShrink={0} marginRight={1}>
          <text fg={theme.fg.muted}>Type</text>
        </box>
        <text fg={theme.fg.muted}>Value</text>
      </box>
      <box
        ref={props.rowsRef}
        flexDirection="column"
        flexGrow={1}
        overflow="hidden"
      >
        <For each={props.state.watch.rows}>
          {(row, index) => {
            const selected = () => focused() && props.state.watch.first + index() === props.state.watch.cursor
            const marker = () => (row.expandable ? (row.expanded ? "-" : "+") : " ")
            return (
              <box
                height={1}
                flexDirection="row"
                flexShrink={0}
                paddingLeft={2}
                backgroundColor={selected() ? theme.bg.element : undefined}
              >
                <box width="34%" flexShrink={0} overflow="hidden" marginRight={1}>
                  <text fg={theme.fg.primary}>
                    {`${"  ".repeat(row.depth)}${marker()} ${row.name}`}
                  </text>
                </box>
                <box width="26%" flexShrink={0} overflow="hidden" marginRight={1}>
                  <text fg={theme.fg.muted}>{row.type}</text>
                </box>
                <box flexGrow={1} overflow="hidden">
                  <text fg={theme.fg.code}>{row.value}</text>
                </box>
              </box>
            )
          }}
        </For>
      </box>
      <box
        height={1}
        flexDirection="row"
        flexShrink={0}
        paddingLeft={2}
        backgroundColor={addSelected() ? theme.bg.element : undefined}
      >
        <Show when={watchEditing()} fallback={<text fg={theme.fg.muted}>Add item to watch</text>}>
          <text fg={theme.fg.muted}>{"watch: "}</text>
          <EditInline text={props.state.edit.text} />
        </Show>
      </box>
    </box>
  )
}

function Stack(props: { state: Snapshot }) {
  const focused = () => props.state.panel === Panel.Stack
  const leaf = (path: string) => path.split("/").pop() ?? path

  return (
    <box flexDirection="column" flexGrow={2} flexBasis={0} overflow="hidden">
      <PanelHeader title="Call Stack" focused={focused()} />
      <box flexDirection="column" flexGrow={1} overflow="hidden">
        <For each={props.state.frames}>
          {(frame, index) => {
            const selected = () => focused() && props.state.frameCursor === index()
            const active = () => props.state.frameActive === index()
            return (
              <box
                height={1}
                flexDirection="row"
                flexShrink={0}
                paddingLeft={2}
                backgroundColor={selected() ? theme.bg.element : undefined}
              >
                <text fg={theme.current.arrow}>{active() ? "▶ " : "  "}</text>
                <box flexGrow={1} flexDirection="row" overflow="hidden">
                  <box flexShrink={1} overflow="hidden">
                    <text
                      fg={active() ? theme.fg.strong : theme.fg.primary}
                      attributes={active() ? TextAttributes.BOLD : TextAttributes.NONE}
                    >
                      {frame.function}
                    </text>
                  </box>
                  <Show when={frame.file}>
                    <text flexShrink={0} fg={theme.fg.muted}>{`  ${leaf(frame.file)}:${frame.line}`}</text>
                  </Show>
                </box>
              </box>
            )
          }}
        </For>
      </box>
    </box>
  )
}

function Breakpoints(props: { state: Snapshot }) {
  const focused = () => props.state.panel === Panel.Breakpoints

  return (
    <box flexDirection="column" flexGrow={2} flexBasis={0} overflow="hidden">
      <PanelHeader title="Breakpoints" focused={focused()} />
      <box flexDirection="column" flexGrow={1} overflow="hidden">
        <For each={props.state.breakpoints}>
          {(bp, index) => {
            const selected = () => focused() && props.state.bpCursor === index()
            return (
              <box
                height={1}
                flexDirection="row"
                flexShrink={0}
                paddingLeft={2}
                backgroundColor={selected() ? theme.bg.element : undefined}
              >
                <text fg={bp.active ? theme.danger : theme.fg.muted}>{"● "}</text>
                <box flexGrow={1} flexDirection="row" overflow="hidden">
                  <text fg={bp.active ? theme.fg.primary : theme.fg.muted}>
                    {`${props.state.files[bp.file]?.name ?? "?"}:${bp.line}`}
                  </text>
                  <Show when={bp.condition}>
                    <text fg={theme.fg.muted}>{`  ${bp.condition}`}</text>
                  </Show>
                </box>
                <Show when={bp.hits > 0}>
                  <text fg={theme.fg.muted}>{`${bp.hits} `}</text>
                </Show>
              </box>
            )
          }}
        </For>
      </box>
    </box>
  )
}

function StatusBar(props: { state: Snapshot; display: (path: string) => string }) {
  const path = () => (props.state.binary ? props.display(props.state.binary) : "")
  const searching = () => props.state.edit.open && props.state.edit.target === EditTarget.Search
  const split = () => {
    const parts = path().split("/")
    return { parent: parts.slice(0, -1).join("/"), leaf: parts.at(-1) ?? "" }
  }
  const run = () => {
    switch (props.state.runState) {
      case RunState.Launching:
        return { label: "● launching", fg: theme.accent }
      case RunState.Running:
        return { label: "● running", fg: theme.success }
      case RunState.Stopped:
        return { label: "● paused", fg: theme.current.arrow }
      case RunState.Exited:
        return {
          label: `○ exited (${props.state.exitCode})`,
          fg: props.state.exitCode === 0 ? theme.fg.muted : theme.danger,
        }
    }
    return undefined
  }

  return (
    <box height={1} flexDirection="row" backgroundColor={theme.bg.panel} flexShrink={0} paddingLeft={1} paddingRight={1}>
      <text fg={theme.accent} attributes={TextAttributes.BOLD}>
        dbg
      </text>
      <Show when={path()} fallback={<text fg={theme.fg.muted}>{"  no binary"}</text>}>
        <text>
          {"  "}
          <span style={{ fg: theme.fg.muted }}>{split().parent ? `${split().parent}/` : ""}</span>
          <span style={{ fg: theme.fg.primary }}>{split().leaf}</span>
        </text>
      </Show>
      <Show when={searching()}>
        <text>
          {"  "}
          <span style={{ fg: theme.accent }}>/</span>
          <span style={{ fg: theme.fg.strong }}>{props.state.edit.text}</span>
          <span style={{ fg: theme.fg.strong }}>█</span>
        </text>
      </Show>
      <box flexGrow={1} />
      <Show when={run()}>
        {(r) => <text fg={r().fg}>{`${r().label}  `}</text>}
      </Show>
      <text fg={theme.fg.muted}>
        {`Ln ${props.state.cursorLine + 1}, Col ${props.state.cursorCol + 1}`}
      </text>
    </box>
  )
}

function PickModal(props: { state: Snapshot }) {
  const dimensions = useTerminalDimensions()
  const width = () => Math.min(96, Math.floor(dimensions().width * 0.6))
  const height = () => Math.floor(dimensions().height * 0.65)

  return (
    <box
      position="absolute"
      left={0}
      top={0}
      width={dimensions().width}
      height={dimensions().height}
      zIndex={10}
      alignItems="center"
      paddingTop={Math.floor((dimensions().height - height()) / 3)}
      backgroundColor={theme.backdrop}
    >
      <box width={width()} height={height()} flexDirection="column" backgroundColor={theme.bg.panel}>
        <box flexGrow={1} backgroundColor={theme.bg.app} overflow="hidden" paddingLeft={1} paddingTop={1}>
          <Show when={props.state.pick.preview}>
            <code
              content={props.state.pick.preview}
              filetype="c"
              syntaxStyle={syntaxStyle}
              fg={theme.fg.code}
              wrapMode="none"
              selectable={false}
            />
          </Show>
        </box>
        <box flexDirection="column" flexShrink={0}>
          <For each={props.state.pick.rows}>
            {(row) => {
              const selected = () => row.index === props.state.pick.cursor
              return (
                <box
                  height={1}
                  flexDirection="row"
                  paddingLeft={2}
                  backgroundColor={selected() ? theme.selected.bg : undefined}
                >
                  <text
                    fg={selected() ? theme.selected.fg : theme.fg.primary}
                    attributes={selected() ? TextAttributes.BOLD : TextAttributes.NONE}
                  >
                    {row.label}
                  </text>
                </box>
              )
            }}
          </For>
        </box>
        <box height={1} flexDirection="row" backgroundColor={theme.bg.element} flexShrink={0} paddingLeft={1}>
          <text fg={theme.accent} attributes={TextAttributes.BOLD}>
            {"> "}
          </text>
          <text fg={theme.fg.strong}>{props.state.pick.query}</text>
          <text fg={theme.fg.strong}>█</text>
        </box>
      </box>
    </box>
  )
}
