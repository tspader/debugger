import { addDefaultParsers } from "@opentui/core"
import { join } from "node:path"

const wasm = join(import.meta.dir, "..", "node_modules", "tree-sitter-wasms", "out", "tree-sitter-c.wasm")
const highlights = join(import.meta.dir, "..", "assets", "queries", "c", "highlights.scm")

addDefaultParsers([
  {
    filetype: "c",
    aliases: ["h"],
    wasm,
    queries: { highlights: [highlights] },
  },
])
