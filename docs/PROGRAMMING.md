# Programming on the PicoCalc — Satchel/OS 7

[Handbook](HANDBOOK.md) · [Tutorial](TUTORIAL.md) · [Command Reference](COMMANDS.md)

The PicoCalc can be used as a self-contained programming machine. The
interpreters are deliberately small, bounded implementations rather than
full desktop language environments. Keep program files small, save often,
and run only trusted source. This guide is for on-device programming;
[PROGRAMMING_GUIDE.md](PROGRAMMING_GUIDE.md) is the separate firmware
contributor guide.

## Working with a project

Create a new /WORK folder if needed, run `hbwork /WORK`, then N to create
a new source file, E/Enter to edit, V to view, Esc/Q to leave. The editor
Ctrl+R runs the buffer without saving; Ctrl+Q steps supported programs,
Enter advances, C continues and Q stops. Ctrl+S saves, Ctrl+X exits.
`open FILE` reads a document by type without executing it.
See [Workbench workflow](WORKFLOWS.md#2-hb-workbench-and-the-editor).

## BASIC

Use `basic` to enter the interpreter, or `basic /WORK/COUNT.BAS` to run a
saved program. In a new .BAS file enter:

```basic
10 PRINT "COUNT"
20 FOR A = 1 TO 5
30 PRINT A
40 NEXT A
50 END
```

The output is COUNT and the values 1 through 5. In the interactive
interpreter type RUN after entering the numbered statements.
Satchel BASIC uses integer arithmetic and single-letter numeric variables,
not a full contemporary BASIC dialect. See the [tutorial](TUTORIAL.md)
and [technical reference](TECHNICAL_REFERENCE.md).

## Tiny C

Enter `tcc` or `tinyc`, or use a .TC file with the editor. The
interactive examples from the tutorial are:

```c
int n = 4;
print(n);
n = n + 3;
```

Use `vars` in the interactive interpreter to inspect variables.
This is an interpreted subset, not a C compiler or operating-system API.
Do not assume standard libraries, floating-point types or full C semantics.

## Forth

Run `forth`. Enter one short expression:

```forth
2 3 + .
```

This should print 5. It uses a bounded stack and a small word set; the
hardware/graphics/sound words are listed in [COMMANDS.md](COMMANDS.md#script-bindings).
Do not drive pins or connect accessories without checking `hw pins`
and the [hardware reference](HARDWARE.md). This Forth implementation lacks
general loops and conditionals noted in the command reference.

## HB PILOT

Run `pilot` for its built-in demo, or `pilot /WORK/HELLO.PIL` with a
saved compatible source. HB PILOT is the embedded interpreter, not the
desktop HB PILOT application. Check the current interpreter's help and
[technical reference](TECHNICAL_REFERENCE.md) for supported commands.
Use the built-in demo to learn the supported syntax before creating
your own file. Do not assume all historical PILOT dialects are implemented.

## RASH scripts

Save a new text file /WORK/START.SH with these safe commands:

```text
pwd
ls
calc 7*9
```

Run `script /WORK/START.SH`. RASH supports shell history, aliases,
variable and arithmetic expansion, conditional sequences, redirection and
bounded buffered pipelines. See [command reference](COMMANDS.md#conventions).
In scripts `sleep MS` uses milliseconds; `sleep` without arguments
turns off the display until a key wakes it. Redirection can truncate files
with a single >, so choose new output names.

## Native BITE applications

Native BITE modules use the stable ABI; they execute in the firmware's
address space and have its privileges. They are not sandboxed. Use
the [SDK](../tools/sdk/README.md), [ABI specification](ABI.md) and
[standalone applications](../standalone-apps/README.md) for host builds,
header/architecture/size compatibility and examples. MIT-licensed
first-party SDK files are separate from the GPL-3.0-only firmware and
first-party standalone applications. See [licensing policy](LICENSING-POLICY.md).
Build and test the exact module, including loader and hardware acceptance;
installation through Depot verifies bytes and compatibility but does not
execute a module or sign code. James reviews each submitted version.

## Debugging checklist

1. Reproduce using a small known-good input; note the firmware version.
2. Save a copy of the original source; run the buffer or saved file.
3. Step supported code, inspect results and isolate the smallest failure.
4. Use `sysinfo` for memory and handle health and `kbdtest` for input.
5. Stop on unexpected file writes or hardware behaviour. Preserve original
   files and report minimal non-sensitive reproduction steps.
