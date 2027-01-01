#!/usr/bin/env python3
"""Controls the screens of a display board from the PC, for hardware tests.

The board needs a test build (-DOSD_SCRIPT), see docs/development.md. All
commands are listed in OmniSpoolDevice/src/port/OsdScript.inc; leave out the "!".
More commands, of this program only:

  wait SECONDS KEY=VALUE [COMMAND]  repeats COMMAND (state) until its answer has it
  pause SECONDS                     the board and --reader go on
  put FILE                          into the folder of the password files

A tap can write or reset the tag on the reader, with --reader the tag there.
"""

import argparse
import collections
import os
import select
import signal
import sys
import termios
import time
import tty

LINE = 300  # longest line, MAX_LINE of the sketch
SLOW = ("sd", "net", "web", "ota", "data", "tiger", "tone")  # the screens answer


class Failed(Exception):
    pass


class Port:
    def __init__(self, path):
        self.path = path
        self.fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        try:
            tty.setraw(self.fd)
        except termios.error as error:
            raise Failed(f"{path}: not a serial port") from error
        mode = termios.tcgetattr(self.fd)
        mode[2] = (mode[2] | termios.CLOCAL | termios.CREAD) & ~termios.HUPCL  # closing resets no board
        mode[4] = mode[5] = termios.B115200
        termios.tcsetattr(self.fd, termios.TCSANOW, mode)
        self.rest = b""

    def fileno(self):
        return self.fd

    def lines(self):
        try:
            data = os.read(self.fd, 4096)
        except BlockingIOError:
            return []
        except OSError as error:
            raise Failed(f"{self.path}: {error.strerror}") from error
        if not data:
            raise Failed(f"{self.path}: connection lost")
        *whole, self.rest = (self.rest + data).split(b"\n")
        return [line.strip().decode("utf-8", "replace") for line in whole]

    def send(self, line):
        data = line.encode() + b"\n"
        while data:
            select.select([], [self.fd], [])
            try:
                data = data[os.write(self.fd, data):]
            except OSError as error:
                raise Failed(f"{self.path}: {error.strerror}") from error


def parts(line, size):
    """Pieces that neither start nor end with a space: the board trims them."""
    found = []
    while len(line.encode()) > size:
        end = size
        while len(line[:end].encode()) > size or line[end - 1].isspace() or line[end].isspace():
            end -= 1
            if end == 0:
                raise Failed("a reply of the reader cannot be split")
        found.append(line[:end])
        line = line[end:]
    return found + [line]


class Display:
    def __init__(self, port, reader=None, wait=20):
        self.port, self.reader, self.wait = port, reader, wait
        self.queue = collections.deque()  # one at a time, its buffer is small
        self.current = None
        self.asked = 0  # requests without a reply

    def pump(self, seconds):
        """Passes everything on that comes within this time or the first part of it."""
        if self.current is None and self.queue:
            self.current = self.queue.popleft()
            self.port.send(self.current[0])
        ready = select.select([p for p in (self.port, self.reader) if p], [], [], seconds)[0]
        if self.reader in ready:
            for line in filter(None, self.reader.lines()):
                self.reply(line)
        if self.port in ready:
            for line in self.port.lines():
                self.take(line)

    def take(self, line):
        if line.startswith("!request "):
            if self.reader:
                self.asked += 1
                self.reader.send(line.removeprefix("!request "))
        elif line.startswith("!") and self.current is not None:
            self.current[1].append(line)
            self.current = None

    def reply(self, line):
        if '"event":' not in line:
            self.asked = 0
        *first, last = parts(line, LINE - len("!reply+ "))
        for part in first:
            self.queue.append(("!reply+ " + part, []))
        self.queue.append(("!reply " + last, []))

    def ask(self, command):
        line = "!" + command
        if len(line.encode()) > LINE:
            raise Failed("command too long")
        answer = []
        self.queue.append((line, answer))
        end = time.monotonic() + self.wait
        while not answer:
            if time.monotonic() > end:
                raise Failed(f"no answer to {line}; is this a test build?")
            self.pump(0.1)
        text = answer[0]
        if text == "!error" or text in ("!sd unknown", "!net unknown", "!sd timeout", "!net timeout"):
            raise Failed(f"{line}: {text}")
        return text.partition(" ")[2] if command.split()[0] in SLOW + ("state",) else text

    def settle(self):
        """Waits for the last reply: the screens would wait two minutes for it."""
        end = time.monotonic() + self.wait
        while (self.asked or self.queue or self.current) and time.monotonic() < end:
            self.pump(0.1)

    def release(self):
        """The screens ask their own reader again."""
        self.queue.clear()
        self.current = None  # its answer may never come
        self.wait = 1
        try:
            self.ask("reader 0")
        except Failed:
            pass  # the first failure counts

    def pause(self, seconds):
        end = time.monotonic() + seconds
        while (left := end - time.monotonic()) > 0:
            self.pump(min(left, 0.1))

    def until(self, seconds, value, command):
        end = time.monotonic() + seconds
        while value not in (answer := self.ask(command)).split():
            if time.monotonic() > end:
                raise Failed(f"no {value} within {seconds:g} s: {answer}")
            self.pause(0.2)
        return answer

    def put(self, path):
        name = os.path.basename(path)
        with open(path, "rb") as file:
            content = file.read()
        self.ask(f"sd cut {name}")
        size = (LINE - len(f"!sd put {name} ")) // 2
        for at in range(0, len(content), size):
            if self.ask(f"sd put {name} {content[at:at + size].hex()}") != "ok=1":
                raise Failed(f"{name} was not saved")
        return f"{len(content)} bytes"

    def run(self, command):
        word, *rest = command.split()
        try:
            if word == "wait":
                return self.until(float(rest[0]), rest[1], " ".join(rest[2:]) or "state")
            if word == "pause":
                return self.pause(float(rest[0])) or "done"
            if word == "put":
                return self.put(rest[0])
        except (IndexError, ValueError) as error:
            raise Failed(f"{command}: arguments missing or wrong") from error
        except OSError as error:
            raise Failed(f"{command}: {error.strerror}") from error
        return self.ask(command)


def stop(number, _frame):
    signal.signal(number, signal.SIG_IGN)  # SIGHUP may come twice
    sys.exit(128 + number)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("port", help="USB-C port of the display board")
    p.add_argument("command", nargs="*", help='e.g. "tap 160 200"; none: one per line from the standard input')
    p.add_argument("--reader", metavar="PORT", help="board whose reader answers the screens instead of their own")
    options = p.parse_intermixed_args()
    for number in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP):
        if signal.getsignal(number) != signal.SIG_IGN:  # as nohup sets it
            signal.signal(number, stop)
    display = None
    try:
        display = Display(Port(options.port), Port(options.reader) if options.reader else None)
        try:
            if options.reader:
                display.ask("reader 1")
            for line in options.command or sys.stdin:
                command = line.strip().removeprefix("!")
                if command and not command.startswith("#"):
                    print(f"{command}: {display.run(command)}", flush=True)
            if options.reader:
                display.settle()
                display.ask("reader 0")
        except BaseException:
            if options.reader:
                display.release()
            raise
    except Failed as error:
        print(error, file=sys.stderr)
        return 1
    except OSError as error:
        print(f"{error.filename}: {error.strerror}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
