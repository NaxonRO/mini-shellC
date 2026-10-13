# Mini-Shell in C

A Bash-like command interpreter for Linux, written in C on top of POSIX process and file APIs (`fork`, `execvp`, `waitpid`, `pipe`, `dup2`, `open`, `chdir`, `setenv`).

## Features

| Feature | Syntax |
|---------|--------|
| Run programs (from `PATH`, relative or absolute paths) | `./sum 2 4 1`, `ls -l` |
| Built-in commands | `cd <dir>`, `exit`, `quit` |
| Environment variables (inherited, assigned, expanded; undefined variables expand to `""`) | `NAME="John"`, `./prog $NAME` |
| Sequential execution | `cmd1; cmd2` |
| Parallel execution | `cmd1 & cmd2` |
| Pipes, including chains | `cmd1 \| cmd2 \| cmd3` |
| Conditional execution | `cmd1 && cmd2`, `cmd1 \|\| cmd2` |
| Input redirection | `< file` |
| Output and error redirection | `> file`, `2> file`, `&> file` |
| Append mode | `>> file`, `2>> file` |

Operator priority, from highest to lowest: `|`, then `&&` / `||`, then `&`, then `;`.

## How it works

The command line is parsed into a binary tree of commands. The parser is generated with flex/bison and lives in `util/parser/`. `parse_command()` walks the tree recursively:

- **Simple command** (`parse_simple`):
  - Built-ins run in the shell process itself. For `cd`, redirections are applied temporarily and then restored by saving and restoring the original file descriptors.
  - `VAR=value` assignments call `setenv`.
  - Anything else is executed with `fork()` + `execvp()`. In the child process, the redirections are applied with `open()` + `dup2()` before `exec`. The parent waits with `waitpid()` and returns the exit status.
- **`;`** runs the left subtree, then the right one.
- **`&`** forks one child for each subtree, so the two run concurrently, then waits for both.
- **`&&` / `||`** run the right subtree only if the left one succeeded or failed, respectively.
- **`|`** creates an anonymous `pipe()` and forks two children. The writer's stdout and the reader's stdin are redirected to the two ends of the pipe. Longer pipelines follow from the recursion on the tree.

Unknown commands print `Execution failed for '<cmd>'` and return a non-zero exit code.

## Build & run

Requires `gcc` and `make`. The generated parser sources are included, so flex and bison are not needed.

```bash
cd src
make
./mini-shell
> echo hello | tr a-z A-Z > out.txt && cat out.txt
HELLO
```

## Repository layout

```
src/cmd.c        command execution: built-ins, fork/exec, redirections, operators
src/utils.c      word expansion (environment variables) and argv construction
src/main.c       read-eval loop
util/parser/     flex/bison command-line parser
```

## Credits

Developed as an assignment for the *Operating Systems* course at the Faculty of Automatic Control and Computers, Politehnica University of Bucharest (2024). The course team provided the parser in `util/parser/` and the skeleton. The command execution logic in `src/` is my own work.
