# Environment file

`eenv/env_file.hpp` lets a program be run during development without exporting every variable. It is opt-in: `from_env<T>()` without argument never reads a file.

```cpp
#include "eenv/eenv.hpp"
#include "eenv/env_file.hpp"

auto settings = eenv::from_env<Settings>(eenv::EnvFile{"dev.env"});
```

The path is always given by the caller. No file is searched for, and the process environment is never modified.

Include `eenv/eenv.hpp` (or `eenv/annotations.hpp`) before `eenv/env_file.hpp` to enable annotations.

## Precedence

Each field takes the first value found in:

1. the process environment, even when the variable is defined but empty;
2. the file;
3. `env::default_value`;
4. the member initializer.

A value from the file satisfies `env::required`. Keys follow the case rules of the field (`env::case_sensitive`). For a case-insensitive field, two keys which differ only by case are reported as ambiguous.

## Syntax

```text
# A comment
HOST=localhost
GREETING="  kept verbatim # not a comment "
TOKEN='also verbatim'
```

| Rule | Behaviour |
| :--- | :-------- |
| Key | `[A-Za-z_][A-Za-z0-9_]*`, immediately followed by `=` |
| Unquoted value | surrounding spaces and tabs are trimmed |
| Quoted value | taken verbatim, only blanks may follow the closing quote |
| `#` | comment as the first non-blank character; rejected after a blank in an unquoted value |
| Escapes, `$VAR`, `export`, multi-line values | not supported |
| Key defined twice | rejected |
| Line endings | LF or CRLF, a UTF-8 byte order mark is ignored |

Keys which no field uses are ignored, but their lines must still be valid.

## Errors

An unreadable or malformed file throws `eenv::EnvFileError`, which carries the line number (`line()`, 0 for the file as a whole). Its message never quotes the content of the file. Field errors are reported by `SettingsError` as usual.

## Difference with systemd `EnvironmentFile=`

The format is close to the one of systemd but is not identical. Do not assume that a file written for one is read the same way by the other. In particular, eenv processes no backslash escape and joins no lines, does not treat `;` as a comment, and rejects duplicate keys.
