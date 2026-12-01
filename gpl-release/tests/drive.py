#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run a curses program in a pseudo-terminal and feed it keystrokes.

usage: drive.py TRANSCRIPT KEY... -- COMMAND [ARGS...]

Each KEY is sent once the program's output has settled; backslash
escapes such as \\n are interpreted.  The raw terminal output is saved
in TRANSCRIPT.  Exits with the program's exit status (or 124 if the
program is still running at the end and had to be killed).
"""
import os, pty, select, signal, struct, sys, time
try:
    import fcntl, termios
except ImportError:
    fcntl = termios = None

SETTLE = float(os.environ.get('DRIVE_SETTLE', '1.0'))
TAIL = int(os.environ.get('DRIVE_TAIL', '60'))

args = sys.argv[1:]
transcript = args.pop(0)
split = args.index('--')
keys, cmd = args[:split], args[split + 1:]

pid, fd = pty.fork()
if pid == 0:
    os.environ['TERM'] = 'vt100'
    os.environ['LINES'] = '24'
    os.environ['COLUMNS'] = '80'
    os.execvp(cmd[0], cmd)

if fcntl is not None:
    fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack('HHHH', 24, 80, 0, 0))

out = bytearray()

def drain(settle):
    """Read until the output has been quiet for `settle` seconds."""
    end = time.time() + settle
    while time.time() < end:
        ready, _, _ = select.select([fd], [], [], 0.1)
        if ready:
            try:
                data = os.read(fd, 65536)
            except OSError:
                return False
            if not data:
                return False
            out.extend(data)
            end = time.time() + settle
    return True

alive = drain(SETTLE * 2)
for key in keys:
    if not alive:
        break
    os.write(fd, key.encode().decode('unicode_escape').encode('latin-1'))
    alive = drain(SETTLE)
for _ in range(TAIL):
    if not drain(0.5):
        break

status = None
for _ in range(40):
    done, st = os.waitpid(pid, os.WNOHANG)
    if done == pid:
        status = 128 + os.WTERMSIG(st) if os.WIFSIGNALED(st) else os.WEXITSTATUS(st)
        break
    time.sleep(0.25)
if status is None:
    os.kill(pid, signal.SIGKILL)
    os.waitpid(pid, 0)
    status = 124

with open(transcript, 'wb') as f:
    f.write(out)
sys.exit(status)
