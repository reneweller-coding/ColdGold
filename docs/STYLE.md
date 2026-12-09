# Code style

The C++ of Cold Gold follows the programming guideline of the Computer Graphics and Virtual Reality group of the
Universität Bremen (CGVR, <https://cgvr.informatik.uni-bremen.de/progr/guidelines.shtml>): its layout, its names and
its comment template, as Sunstreak does. Where the code does something else, this page says what and why.
`.clang-format` is Sunstreak's file.

## Layout

`.clang-format` at the root lays the code out; run it on what you change:

    clang-format -i --style=file <files>

- Braces on lines of their own, under each other (no K&R).
- Spaces inside parentheses: `if ( x > 0 )`, `f( a, b )`; a space either side of a binary operator.
- The pointer and reference sign at the name: `float *out`, `const Hill &hill`.
- Four spaces a level, no tabs.
- Declarations in a row and their trailing `///<` comments in columns.
- Comments are never reflowed and string literals never split, and the includes keep the order they were written in.

The generated `src/IconPng.h` (written by `tools/make_icon.py`) is not formatted.

## Names

| What | How | Example |
|---|---|---|
| classes, structs | upper camel case | `CameraRig` |
| functions, methods | lower camel case | `inrunAt()` |
| data members | `m_` | `m_speed` |
| static data members | `M_` | (none so far) |
| constants | upper camel case, no `k` | `PhysicsStep` |
| enum types | upper camel case and `E` | `PhaseE` |
| enumerators | capitals | `PhaseE::FLIGHT` |
| structs of plain data | upper camel case and `S` | `HillSpecS` |
| macros | capitals, the prefix `COLDGOLD_` | `COLDGOLD_ROOT` |
| namespace | short, small | `coldgold` |

## Documentation

The comment template of the guideline, written for Doxygen:

- Every file starts with a `/** @file ... */` block: `@brief`, what the file is for, `@author`.
- Every function has a `/** ... */` block: `@brief`, one `@param[in]`, `@param[out]` or `@param[in,out]` per
  parameter in the order of the signature, `@return` for anything but `void`, `@pre` where the function asks something
  of its caller. There is no `@throw`: the code throws no exceptions.
- Members, enumerators, constants and type aliases have a `///<` comment behind them or a block before them.

## Where the code does something else

- **120 columns, not 80.** The guideline allows exceptions to its 80; the physics' and the scenery's parameter lists
  would otherwise break nearly every call.
- **Enum types start with a capital** (`PhaseE`, the guideline writes `myEnumTypeE`): they are types like the
  classes.
- **Local variables in lower camel case** (`landAngle`): they read like the parameters and members they come from.
- **Accessors are named after what they give** (`phase()`, `posture()`, `report()`), not `getPhase()`, as in the
  standard library.
- **The few global variables** of a file live in its anonymous namespace and start with `g_` (`g_params`, what the
  game hands the audio thread).
- **Names the outside world knows stay as they are**: the keys of the settings and the records, the command line's
  options, the strings on the screen.
- **The guideline's language rules are not taken over:** the classes follow the rule of zero, only polymorphic classes
  have a virtual destructor, a parameter may be a non-const reference (documented `[out]` or `[in,out]`), small inline
  functions stay in the class, no exceptions are thrown.
- **Skin.h and Skin.cpp** come from Dark Concordance (its skinned figures) and keep their own, terser comments.
