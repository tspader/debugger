import { createEffect, createMemo, For, onCleanup, onMount, Show } from "solid-js"
import { createStore, reconcile } from "solid-js/store"
import { useKeyboard, useTerminalDimensions } from "@opentui/solid"
import type { LineNumberRenderable, ScrollBoxRenderable, KeyEvent } from "@opentui/core"
import { Dbg, type Snapshot } from "./ffi"
import { translateKey } from "./keys"
import { theme, syntaxStyle } from "./theme"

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

  const refresh = () => setState(reconcile(dbg.snapshot()))

  // The source viewport height is the core's view_lines; read the computed
  // layout height rather than guessing from terminal dimensions.
  const syncViewLines = () => {
    if (source && source.height > 0) dbg.viewLines(source.height)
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

  return (
    <box
      width={dimensions().width}
      height={dimensions().height}
      flexDirection="column"
      backgroundColor={theme.bg.app}
    >
      <TabBar state={state} />
      <Source state={state} text={fileText()} scrollRef={(r) => (source = r)} />
      <StatusBar state={state} root={props.root} />
      <Show when={state.pick.open}>
        <PickModal state={state} />
      </Show>
    </box>
  )
}

function TabBar(props: { state: Snapshot }) {
  return (
    <box height={1} flexDirection="row" backgroundColor={theme.bg.panel} flexShrink={0}>
      <For each={props.state.files}>
        {(file, index) => (
          <text
            fg={index() === props.state.activeFile ? theme.fg.strong : theme.fg.muted}
            bg={index() === props.state.activeFile ? theme.bg.header : theme.bg.panel}
          >
            {` ${file.name} `}
          </text>
        )}
      </For>
    </box>
  )
}

function Source(props: { state: Snapshot; text: string; scrollRef: (r: ScrollBoxRenderable) => void }) {
  let scroll: ScrollBoxRenderable | undefined
  let gutter: LineNumberRenderable | undefined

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
          content={props.text}
          filetype="c"
          syntaxStyle={syntaxStyle}
          fg={theme.fg.code}
          wrapMode="none"
          selectable={false}
        />
      </line_number>
    </scrollbox>
  )
}

function StatusBar(props: { state: Snapshot; root: string }) {
  const display = (path: string) => {
    const prefix = props.root.replace(/\/+$/, "") + "/"
    return path.startsWith(prefix) ? path.slice(prefix.length) : path
  }

  return (
    <box height={1} flexDirection="row" backgroundColor={theme.bg.header} flexShrink={0}>
      <Show when={props.state.edit.open} fallback={<StatusInfo state={props.state} display={display} />}>
        <text fg={theme.fg.strong}>{` watch: ${props.state.edit.text}█`}</text>
      </Show>
    </box>
  )
}

function StatusInfo(props: { state: Snapshot; display: (path: string) => string }) {
  return (
    <>
      <text fg={theme.accent} bg={theme.bg.header}>
        {" dbg "}
      </text>
      <text fg={theme.fg.primary} bg={theme.bg.header}>
        {props.state.binary ? ` ${props.display(props.state.binary)} ` : " no binary "}
      </text>
      <box flexGrow={1} />
      <text fg={theme.fg.muted} bg={theme.bg.header}>
        {`Ln ${props.state.cursorLine + 1}, Col ${props.state.cursorCol + 1} `}
      </text>
    </>
  )
}

function PickModal(props: { state: Snapshot }) {
  const dimensions = useTerminalDimensions()
  const width = () => Math.floor(dimensions().width * 0.55)
  const height = () => Math.floor(dimensions().height * 0.65)
  const left = () => Math.floor((dimensions().width - width()) / 2)
  const top = () => Math.floor((dimensions().height - height()) / 2)

  return (
    <box
      position="absolute"
      left={left()}
      top={top()}
      width={width()}
      height={height()}
      zIndex={10}
      flexDirection="column"
      backgroundColor={theme.bg.panel}
      border
      borderColor={theme.accent}
    >
      <box flexGrow={1} backgroundColor={theme.bg.app} overflow="hidden">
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
          {(row) => (
            <box
              height={1}
              flexDirection="row"
              backgroundColor={row.index === props.state.pick.cursor ? theme.pickSelected : undefined}
            >
              <text fg={row.index === props.state.pick.cursor ? theme.accent : theme.bg.panel}>{"> "}</text>
              <text fg={row.index === props.state.pick.cursor ? theme.fg.strong : theme.fg.primary}>{row.label}</text>
            </box>
          )}
        </For>
      </box>
      <box height={1} flexDirection="row" backgroundColor={theme.bg.header} flexShrink={0}>
        <text fg={theme.accent}>{"> "}</text>
        <text fg={theme.fg.strong}>{props.state.pick.query}</text>
        <text fg={theme.fg.strong}>█</text>
      </box>
    </box>
  )
}
