# Conquer Documentation

This directory contains the documentation for the Conquer multi-player
fantasy wargame.  Each file is one section of the manual and also
becomes one of the help files shown inside the game.

| Section | Contents |
|---|---|
| [Helpfiles](Helpfiles.md) | The Conquer Documentation Sections |
| [Overview](Overview.md) | A General View of Conquer |
| [Functions](Functions.md) | The List of Commands |
| [Display](Display.md) | Conquer Data Display Routines |
| [Sectors](Sectors.md) | Sector Information |
| [Nations](Nations.md) | Racial Traits and National Roles |
| [Economics](Economics.md) | Economic Management |
| [Movement](Movement.md) | Unit Relocation |
| [Warfare](Warfare.md) | Military Units and Combat |
| [Powers](Powers.md) | Magical Powers |
| [Xchanges](Xchanges.md) | Communication Between Players |
| [Beginnings](Beginnings.md) | Beginners Hints |
| [God-Powers](God-Powers.md) | Conquer God Mode |
| [Customize](Customize.md) | Conquer Customization Settings |
| [Quickies](Quickies.md) | Charts and Summaries |
| [Version](Version.md) | Version Information |

## How the help files are made

`make build` compiles `mdhelp.c` and uses it to turn every `NAME.md`
into `NAME.doc`, the plain text format read by the in-game pager;
`make install` copies the `.doc` files into the game's data directory.
No other tools are needed.

The documentation was originally written with a set of roff macros
(formatted with nroff for the game, and troff for a printed manual).
In 2025 it was converted to Markdown; the help files produced from it
keep the original layout.

## Writing documentation

`mdhelp` understands only the small part of Markdown used here, so
please stick to it:

| Markdown | Help file | Original roff macro |
|---|---|---|
| `# Title` | not shown (chapter title of the manual) | `.CH` |
| `## Title` | starts a new help page with a highlighted title | `.CS` / `.CE` |
| plain paragraph | filled and justified, indented 5 columns | `.PP` |
| `- item` after a blank line | blank line, then first line at column 5, the rest at column 10 | `.IT` |
| `- item` directly after another item | as above, without the blank line | `.NT` |
| blank line, then text indented 2 spaces (inside a list) | a further paragraph of the item, at column 10 | `.ST` |
| a line ending in `\` (inside a list item) | line break; the item continues at column 10 | `.TT` |
| a paragraph after a list | ends the list | `.UT` |
| fenced block (three backticks) | shown exactly as written | `.SB` / `.SE`, `.TB` / `.TE` |
| `[For more information, see X](X.md)` | `[For more information, see X]` | `.RF` |
| `\*`, `\_`, `\\`, ... | the character itself | |

Other Markdown (emphasis, tables, numbered lists, HTML) is not
understood and would appear literally in the game.  Avoid tabs inside
fenced blocks, and keep lines of fenced blocks within 80 columns.
