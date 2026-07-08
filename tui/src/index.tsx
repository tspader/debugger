import "./parsers"
import { createCliRenderer } from "@opentui/core"
import { render } from "@opentui/solid"
import { App } from "./App"
import { Dbg } from "./ffi"

function arg(name: string): string | undefined {
  const index = process.argv.indexOf(name)
  return index >= 0 ? process.argv[index + 1] : undefined
}

const root = arg("--root") ?? process.cwd()
const script = arg("--script")
const state = arg("--state") ?? ""
const scrolloff = arg("--scrolloff")

const dbg = new Dbg(root, state)
if (scrolloff !== undefined) dbg.scrolloff(Number(scrolloff))

const renderer = await createCliRenderer({
  targetFps: 30,
  exitOnCtrlC: true,
})

await render(() => <App dbg={dbg} root={root} script={script} />, renderer)
