# The tree-sitter grammars that peek highlights code with, and their highlight queries from nvim-treesitter:
#   parser/<language>.so
#   queries/<language>/highlights.scm
{
  lib,
  symlinkJoin,
  vimPlugins,
}:
let
  inherit (vimPlugins.nvim-treesitter) grammarPlugins queries;

  languages = [
    "asm"
    "awk"
    "bash"
    "bibtex"
    "c"
    "c_sharp"
    "cmake"
    "cpp"
    "css"
    "csv"
    "cuda"
    "dart"
    "desktop"
    "devicetree"
    "diff"
    "dockerfile"
    "elixir"
    "elm"
    "erlang"
    "fennel"
    "fish"
    "fortran"
    "gdscript"
    "git_config"
    "gitcommit"
    "gitignore"
    "glsl"
    "go"
    "gomod"
    "graphql"
    "groovy"
    "haskell"
    "hcl"
    "hlsl"
    "html"
    "hyprlang"
    "ini"
    "java"
    "javascript"
    "json"
    "json5"
    "julia"
    "just"
    "kdl"
    "kotlin"
    "latex"
    "llvm"
    "lua"
    "make"
    "markdown"
    "markdown_inline"
    "matlab"
    "meson"
    "nginx"
    "nim"
    "ninja"
    "nix"
    "nu"
    "ocaml"
    "odin"
    "pascal"
    "perl"
    "php"
    "powershell"
    "prisma"
    "properties"
    "proto"
    "python"
    "qmljs"
    "r"
    "regex"
    "ruby"
    "rust"
    "scala"
    "scheme"
    "scss"
    "sql"
    "ssh_config"
    "svelte"
    "swift"
    "systemverilog"
    "toml"
    "tsx"
    "typescript"
    "typst"
    "vhdl"
    "vim"
    "vue"
    "wgsl"
    "xml"
    "yaml"
    "zig"
    "zsh"
  ];

  # Parts of queries that other queries inherit; there is no grammar for them.
  sharedQueries = [
    "ecma"
    "html_tags"
    "jsx"
    "php_only"
  ];

  pick = set: names: map (name: set.${name}) (builtins.filter (name: set ? ${name}) names);
in
symlinkJoin {
  name = "peek-grammars";
  paths = pick grammarPlugins languages ++ pick queries (languages ++ sharedQueries);
  passthru.missing =
    lib.filter (name: !(grammarPlugins ? ${name} && queries ? ${name})) languages
    ++ lib.filter (name: !(queries ? ${name})) sharedQueries;
}
