"""Check the standard input and the protocols of Edax (Edax, Cassio switch, XBoard, GGS).

- a last line without '\\n' is executed once, and the end of the input ends Edax;
- after "engine-protocol init", the Cassio engine alone reads the standard input;
- the save of the book at the end writes "@save ok=<0|1> file=<book>", and a failed save ends with the exit code 1;
- XBoard: "go" on a finished game sends the result (no move), and "analyze"/"exit" keep the state;
- GGS: the password is sent, but written neither to the standard output nor to the log, and Edax ends when the
  server closes the connection.

Run with Python 3, passing an Edax executable and optionally --cwd for data/eval.dat.
Each case runs Edax with 1 thread and a small hash table, for a few seconds at most.
"""

import argparse
import os
from pathlib import Path
import shutil
import socket
import subprocess
import tempfile
import threading
import time
import unittest

TIMEOUT = 30
COMMAND_ENCODING = "mbcs" if os.name == "nt" else "utf-8"


class Protocol(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="edax-protocol-io-"))
        self.book = self.tmp / "book.dat"

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def test_extract_empty(self):
        source = self.tmp / "empty.txt"
        source.write_bytes(b"")
        for cmd in ("problem", "tofen"):
            with self.subTest(cmd=cmd):
                target = self.tmp / "output.txt"
                target.write_bytes(b"keep")
                self.run_edax([], f"base {cmd} {source} 59 {target}\n".encode(COMMAND_ENCODING))
                self.assertEqual(target.read_bytes(), b"")

    def test_extract_cut_pgn(self):
        source = self.tmp / "input.pgn"
        target = self.tmp / "output.txt"
        for tail in (b'[Event "cut', b'[Event "cut"]\n1. f', b'1. f'):
            source.write_bytes(b'[Event "first"]\n1. f5 *\n' + tail)
            for cmd in ("problem", "tofen"):
                with self.subTest(tail=tail, cmd=cmd):
                    target.write_bytes(b"keep")
                    self.run_edax([], f"base {cmd} {source} 59 {target}\n".encode(COMMAND_ENCODING))
                    self.assertEqual(target.read_bytes(), b"keep")

    def test_extract_incomplete(self):
        source = self.tmp / "input.edx"
        target = self.tmp / "output.txt"
        for cmd in ("problem", "tofen"):
            for partial in (False, True):
                source.unlink(missing_ok=True)
                if partial:
                    games = self.tmp / "games.txt"
                    games.write_bytes(b"f5d6\n")
                    self.run_edax([], f"base convert {games} {source}\n".encode(COMMAND_ENCODING))
                    self.assertGreater(source.stat().st_size, 0)
                    with source.open("ab") as f:
                        f.write(b"x")
                target.write_bytes(b"keep")
                self.run_edax([], f"base {cmd} {source} 59 {target}\n".encode(COMMAND_ENCODING))
                self.assertEqual(target.read_bytes(), b"keep")

    def run_edax(self, args, data):
        result = subprocess.run(
            [str(EXECUTABLE), "-n", "1", "-h", "10", "-book-file", str(self.book)] + args,
            input=data,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            cwd=DIRECTORY,
            timeout=TIMEOUT,
        )
        out = result.stdout.decode(COMMAND_ENCODING)
        self.assertEqual(result.returncode, 0, out)
        return out

    # result of the save of the book at the end: "@save ok=<0|1> file=<book>" (also with -q), exit code 1 if not saved
    def run_save(self, book, commands):
        result = subprocess.run(
            [str(EXECUTABLE), "-q", "-n", "1", "-h", "10", "-book-file", str(book)],
            input=commands, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, cwd=DIRECTORY, timeout=TIMEOUT)
        return result.returncode, result.stdout.decode(COMMAND_ENCODING)

    def test_save_at_end(self):
        code, out = self.run_save(self.book, b"book new 1 1\n")
        self.assertEqual(code, 0, out)
        self.assertEqual(out.count("@save ok=1 file=%s" % self.book), 1, out)
        self.assertTrue(self.book.exists())

    def test_save_at_end_fails(self):
        book = self.tmp / "missing-folder" / "book.dat"
        code, out = self.run_save(book, b"book new 1 1\n")
        self.assertEqual(code, 1, out)
        self.assertEqual(out.count("@save ok=0 file=%s" % book), 1, out)
        self.assertNotIn("@save ok=1", out)

    def test_save_at_end_nothing_to_save(self):
        # (a missing book file gives a new book, saved at the end: the book is made first)
        code, out = self.run_save(self.book, b"book new 1 1\n")
        self.assertEqual(code, 0, out)
        code, out = self.run_save(self.book, b"init\n")
        self.assertEqual(code, 0, out)
        self.assertNotIn("@save", out)

    # result of "book load": "@load ok=<0|1> file=<book>" (also with -q); a book that is not loaded keeps the current one
    def test_book_load_result(self):
        b1, b3 = self.tmp / "b1.dat", self.tmp / "b3.dat"
        missing, bad = self.tmp / "missing.dat", self.tmp / "bad.dat"
        bad.write_bytes(b"not a book\n")
        code, out = self.run_save(self.tmp / "other.dat", ("book new 3 1\nbook save %s\n" % b1).encode(COMMAND_ENCODING))
        self.assertEqual(code, 0, out)
        code, out = self.run_save(self.book, ("book load %s\nbook load %s\nbook load %s\nbook save %s\n" % (b1, missing, bad, b3)).encode(COMMAND_ENCODING))
        self.assertEqual(code, 0, out)
        self.assertEqual(out.count("@load ok=1 file=%s" % b1), 1, out)
        self.assertEqual(out.count("@load ok=0 file=%s" % missing), 1, out)
        self.assertEqual(out.count("@load ok=0 file=%s" % bad), 1, out)
        self.assertEqual(out.count("@load "), 3, out)
        data = b3.read_bytes()
        self.assertEqual(data[:8], b"XADEKOOB", out)  # (form 1, as the book loaded)
        self.assertEqual(int.from_bytes(data[18:22], "little"), 3, out)  # the level of b1: the book loaded is kept

    # NBoard: the save of the book at the end writes "@save ok=<0|1> file=<book>", as the other protocols
    def book_positions(self):
        with self.book.open("rb") as book:
            header = book.read(64)
        if header[:8] == b"XADEKOOB":
            return int.from_bytes(header[38:42], "little")
        self.assertEqual(header[:8], b"NEDXBOOK")
        return int.from_bytes(header[48:56], "little")

    def test_nboard_save_at_end(self):
        code, out = self.run_save(self.book, b"book new 1 4\n")
        self.assertEqual(code, 0, out)
        positions_before = self.book_positions()

        out = self.run_edax(["-q", "-l", "1", "-nboard"],
                            b"nboard 1\ndepth 1\nmove f5\nmove d6\nlearn\n")
        self.assertIn("status Edax is learning", out)
        self.assertEqual(out.count("@save ok=1 file=%s" % self.book), 1, out)
        self.assertGreater(self.book_positions(), positions_before, out)

    # standard input of the Edax protocol
    def test_last_line_without_newline(self):
        out = self.run_edax([], b"help")
        self.assertEqual(out.count("Options must be entered"), 1, out)

    def test_last_line_with_newline(self):
        out = self.run_edax([], b"help\n")
        self.assertEqual(out.count("Options must be entered"), 1, out)

    def test_book_extract_case(self):
        out_lower = self.tmp / "extract-lower.txt"
        out_all = self.tmp / "extract-ALL.txt"
        out_draw_lower = self.tmp / "extract-draw-lower.txt"
        out_draw = self.tmp / "extract-Draw.txt"
        script = (
            "book new 1 6\n"
            "play f5d6c3d3c4\nbook store\n"
            "init\nplay f5f6e6f4e3\nbook store\n"
            f"book extract all {out_lower}\n"
            f"book extract ALL {out_all}\n"
            f"book extract draw {out_draw_lower}\n"
            f"book extract Draw {out_draw}\n"
        ).encode(COMMAND_ENCODING)
        out = self.run_edax(["-l", "1"], script)
        self.assertTrue(out_all.exists(), out)
        self.assertTrue(out_draw.exists(), out)
        self.assertEqual(out_all.read_bytes(), out_lower.read_bytes(), out)
        self.assertEqual(out_draw.read_bytes(), out_draw_lower.read_bytes(), out)
        self.assertGreater(len(out_all.read_text(encoding="ascii").splitlines()), 0, out)
        self.assertFalse((DIRECTORY / "ALL").exists())
        self.assertFalse((DIRECTORY / "Draw").exists())

    def test_open_text_trailing(self):
        saved = self.tmp / "saved.txt"
        for cmd in ("open", "load"):
            for data, expect_warn in (
                (b"f5d6c3d3c4 40-24\n", True),
                (b"f5d6c3d3c4 Black wins\n", True),
                ("f5d6c3d3c4 黒の勝ち\n".encode("utf-8"), True),
                (b"f5d6c3d3c4\nBlack wins\n", False),
            ):
                src = self.tmp / "game.txt"
                src.write_bytes(data)
                saved.unlink(missing_ok=True)
                script = f"play d3\n{cmd} {src}\nsave {saved}\n".encode(COMMAND_ENCODING)
                result = subprocess.run(
                    [str(EXECUTABLE), "-n", "1", "-h", "10", "-book-file", str(self.book)],
                    input=script, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, cwd=DIRECTORY, timeout=TIMEOUT,
                )
                out = result.stdout.decode(COMMAND_ENCODING, errors="replace")
                self.assertEqual(result.returncode, 0, out)
                self.assertEqual(saved.read_text(encoding="ascii").strip().lower(), "f5d6c3d3c4", out)
                if expect_warn:
                    self.assertIn("rest of the line is not read", out)
                self.assertNotIn("Incomplete or damaged game file", out)
            for bad in (b"40-24\n", b"f5d6 a1\n", b"f5d6 a1 c3\n", b"f5d6z9\n"):
                src = self.tmp / "bad.txt"
                src.write_bytes(bad)
                saved.unlink(missing_ok=True)
                script = f"play d3\n{cmd} {src}\nsave {saved}\n".encode(COMMAND_ENCODING)
                out = self.run_edax([], script)
                self.assertIn("Incomplete or damaged game file", out)
                self.assertEqual(saved.read_text(encoding="ascii").strip().lower(), "d3", out)

    def test_cassio_switch(self):
        for end in (b"\n", b""):
            out = self.run_edax([], b"engine-protocol init\nENGINE-PROTOCOL get-version\nENGINE-PROTOCOL quit" + end)
            self.assertLessEqual(out.count("version: Edax"), 1, out)  # (quit clears the commands not done yet)
            self.assertIn("bye bye.", out)

    def test_cassio_switch_eof(self):
        for end in (b"\n", b""):
            out = self.run_edax([], b"engine-protocol init\nENGINE-PROTOCOL get-version" + end)
            self.assertEqual(out.count("version: Edax"), 1, out)
            self.assertIn("bye bye.", out)

    # XBoard (no "quit": read at once from a pipe, it clears the commands before it; the end of the input ends)
    def test_xboard_go_game_over(self):
        full = "/".join(["PPPPPPPP"] * 8)
        out = self.run_edax(["-xboard"], ("xboard\nprotover 2\nsetboard %s w - - 0 1\ngo\n" % full).encode())
        self.assertNotIn("move ", out)
        self.assertEqual(sum(out.count(r) for r in ("1-0 {", "0-1 {", "1/2-1/2 {")), 2, out)  # setboard, then go

    def test_xboard_analyze_exit_keeps_state(self):
        out = self.run_edax(["-xboard"], b"xboard\nprotover 2\nnew\nresult 1-0 {x}\nanalyze\nexit\nanalyze\nexit\n")
        self.assertIn("1 games played", out)

    # GGS
    def test_ggs_password_and_close(self):
        server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        server.bind(("127.0.0.1", 0))
        server.listen(1)
        port = server.getsockname()[1]
        password = "Pw-1a2b3c4d"
        received = []

        def serve():
            conn, _ = server.accept()
            conn.settimeout(TIMEOUT)
            data = b""
            conn.sendall(b": Enter login (yours, or one you'd like to use).\n")
            while b"\n" not in data:
                data += conn.recv(4096)
            conn.sendall(b": Enter your password.\n")
            while (password + "\n").encode() not in data:
                chunk = conn.recv(4096)
                if not chunk:
                    break
                data += chunk
            received.append(data)
            conn.close()

        thread = threading.Thread(target=serve)
        thread.start()
        log = self.tmp / "ggs.log"
        args = ["-ggs", "-ggs-host", "127.0.0.1", "-ggs-port", str(port), "-ggs-login", "tester",
                "-ggs-password", password, "-ggs-log-file", str(log)]
        try:
            out = self.run_edax(args, b"")
        finally:
            thread.join(TIMEOUT)
            server.close()
        self.assertTrue(received and (password + "\n").encode() in received[0], received)
        self.assertNotIn(password, out)
        self.assertIn("(password)", out)
        self.assertIn("[GGS connection closed]", out)
        self.assertNotIn(password, log.read_text(errors="replace"))

    # The end of an earlier match, told after the start of the next one, is not the end of the match being played
    def test_ggs_end_of_an_earlier_match(self):
        server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        server.bind(("127.0.0.1", 0))
        server.listen(1)
        port = server.getsockname()[1]
        received = []

        def serve():
            conn, _ = server.accept()
            conn.settimeout(TIMEOUT)
            data = b""

            def wait(text):
                nonlocal data
                while text not in data:
                    chunk = conn.recv(4096)
                    if not chunk:
                        break
                    data += chunk
                received.append(data)
                data = b""

            conn.sendall(b": Enter login (yours, or one you'd like to use).\n")
            wait(b"tester\n")
            conn.sendall(b": Enter your password.\n")
            wait(b"Hello!\n")
            conn.sendall(b"/os: + match .2 1700 tester 1600 opp s8r14 R\nREADY\n")
            wait(b"tell /os open 0\n")
            conn.sendall(b"/os: - match .1 1700 tester 1600 opp s8r14 R +2.0\nREADY\n")
            time.sleep(1)
            conn.sendall(b"/os: - match .2 1700 tester 1600 opp s8r14 R +2.0\nREADY\n")
            wait(b"tell /os open 1\n")
            time.sleep(0.5)
            conn.close()

        thread = threading.Thread(target=serve)
        thread.start()
        args = ["-ggs", "-ggs-host", "127.0.0.1", "-ggs-port", str(port), "-ggs-login", "tester", "-ggs-password", "Pw-1a2b3c4d", "-ggs-open", "1"]
        try:
            out = self.run_edax(args, b"")
        finally:
            thread.join(TIMEOUT)
            server.close()
        self.assertIn("[match off of .1 ignored: playing .2]", out)
        self.assertEqual(out.count("GGS< tell /os open 1"), 1, out)  # (after the end of .2 only)

    # S4: + match .2, - match .1, join .2 -> match .1 is stored into the book once with .1's match type before .2 overwrites it
    def test_ggs_store_before_next_match(self):
        code, out = self.run_save(self.book, b"book new 1 4\n")
        self.assertEqual(code, 0, out)
        positions_before = self.book_positions()

        server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        server.bind(("127.0.0.1", 0))
        server.listen(1)
        port = server.getsockname()[1]

        board_1 = (
            b"/os: join .1 8 K?\n"
            b"|4\n"
            b"|tester (1700) * 1:00/0:00/0:20\n"
            b"|opp (1600) O 1:00/0:00/0:20\n"
            b"|\n"
            b"|   A B C D E F G H\n"
            b"| 1 - - - - - - - - 1 \n"
            b"| 2 - - - - - - - - 2 \n"
            b"| 3 - - - - - - - - 3 \n"
            b"| 4 - - - O * - - - 4 \n"
            b"| 5 - - - * O - - - 5 \n"
            b"| 6 - - - - - - - - 6 \n"
            b"| 7 - - - - - - - - 7 \n"
            b"| 8 - - - - - - - - 8 \n"
            b"|   A B C D E F G H\n"
            b"|\n"
            b"|* to move\n"
            b"|  1: F5/0.00/1.00\n"
            b"|  2: D6/0.00/1.00\n"
            b"|  3: C3/0.00/1.00\n"
            b"|  4: D3/0.00/1.00\n"
            b"|tester (1700) * 1:00/0:00/0:20\n"
            b"|opp (1600) O 1:00/0:00/0:20\n"
            b"|\n"
            b"|   A B C D E F G H\n"
            b"| 1 - - - - - - - - 1 \n"
            b"| 2 - - - - - - - - 2 \n"
            b"| 3 - - * O - - - - 3 \n"
            b"| 4 - - - O * - - - 4 \n"
            b"| 5 - - - O * * - - 5 \n"
            b"| 6 - - - O - - - - 6 \n"
            b"| 7 - - - - - - - - 7 \n"
            b"| 8 - - - - - - - - 8 \n"
            b"|   A B C D E F G H\n"
            b"|\n"
            b"|O to move\n"
            b"READY\n"
        )
        board_2 = (
            b"/os: join .2 8r14 K?\n"
            b"|0\n"
            b"|move 0 --\n"
            b"|tester (1700) * 1:00/0:00/0:20\n"
            b"|opp (1600) O 1:00/0:00/0:20\n"
            b"|\n"
            b"|   A B C D E F G H\n"
            b"| 1 - - - - - - - - 1 \n"
            b"| 2 - - - - - - - - 2 \n"
            b"| 3 - - - - - - - - 3 \n"
            b"| 4 - - - O * - - - 4 \n"
            b"| 5 - - - * O - - - 5 \n"
            b"| 6 - - - - - - - - 6 \n"
            b"| 7 - - - - - - - - 7 \n"
            b"| 8 - - - - - - - - 8 \n"
            b"|   A B C D E F G H\n"
            b"|\n"
            b"|O to move\n"
            b"READY\n"
        )

        def serve():
            conn, _ = server.accept()
            conn.settimeout(TIMEOUT)
            data = b""

            def wait(text):
                nonlocal data
                while text not in data:
                    chunk = conn.recv(4096)
                    if not chunk:
                        break
                    data += chunk
                data = b""

            conn.sendall(b": Enter login (yours, or one you'd like to use).\n")
            wait(b"tester\n")
            conn.sendall(b": Enter your password.\n")
            wait(b"Hello!\n")
            conn.sendall(b"/os: + match .1 1700 tester 1600 opp 8 R\nREADY\n")
            wait(b"tell /os open 0\n")
            conn.sendall(board_1)
            time.sleep(0.3)
            # Next match starts before old match ends; new match is random (8r14), old was non-random (8)
            conn.sendall(b"/os: + match .2 1700 tester 1600 opp 8r14 R\nREADY\n")
            wait(b"tell /os open 0\n")
            conn.sendall(b"/os: - match .1 1700 tester 1600 opp 8 R +2.0\nREADY\n")
            time.sleep(0.3)
            conn.sendall(board_2)
            time.sleep(0.3)
            conn.sendall(b"/os: - match .2 1700 tester 1600 opp 8r14 R +0.0\nREADY\n")
            wait(b"tell /os open 1\n")
            time.sleep(0.3)
            conn.close()

        thread = threading.Thread(target=serve)
        thread.start()
        args = ["-ggs", "-l", "1", "-ggs-host", "127.0.0.1", "-ggs-port", str(port), "-ggs-login", "tester",
                "-ggs-password", "Pw-1a2b3c4d", "-ggs-open", "1"]
        try:
            out = self.run_edax(args, b"")
        finally:
            thread.join(TIMEOUT)
            server.close()
        self.assertEqual(out.count("[store match]"), 1, out)
        self.assertIn("[match off of .1 ignored: playing .2]", out)
        self.assertGreater(self.book_positions(), positions_before, out)

    # S3: GGS board with trailing space on "|* to move  " and CRLF split across recv() calls without a following line
    def test_ggs_board_trailing_space_and_crlf_split(self):
        server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        server.bind(("127.0.0.1", 0))
        server.listen(1)
        port = server.getsockname()[1]
        played = []

        board_crlf = (
            b"/os: join .3 8 K?\r\n"
            b"|0\r\n"
            b"|move 0 --\r\n"
            b"|tester (1700) * 1:00/0:00/0:20\r\n"
            b"|opp (1600) O 1:00/0:00/0:20\r\n"
            b"|\r\n"
            b"|   A B C D E F G H\r\n"
            b"| 1 - - - - - - - - 1 \r\n"
            b"| 2 - - - - - - - - 2 \r\n"
            b"| 3 - - - - - - - - 3 \r\n"
            b"| 4 - - - O * - - - 4 \r\n"
            b"| 5 - - - * O - - - 5 \r\n"
            b"| 6 - - - - - - - - 6 \r\n"
            b"| 7 - - - - - - - - 7 \r\n"
            b"| 8 - - - - - - - - 8 \r\n"
            b"|   A B C D E F G H\r\n"
            b"|\r\n"
            b"|* to move  \r\n"
        )
        split_at = board_crlf.index(b"| 8 - - - - - - - - 8 \r\n") + len(b"| 8 - - - - - - - - 8 \r")

        def serve():
            conn, _ = server.accept()
            conn.settimeout(5)
            data = b""

            def wait(text):
                nonlocal data
                while text not in data:
                    chunk = conn.recv(4096)
                    if not chunk:
                        break
                    data += chunk
                got = data
                data = b""
                return got

            conn.sendall(b": Enter login (yours, or one you'd like to use).\r\n")
            wait(b"tester\n")
            conn.sendall(b": Enter your password.\r\n")
            wait(b"Hello!\n")
            conn.sendall(board_crlf[:split_at])
            time.sleep(0.15)
            conn.sendall(board_crlf[split_at:])
            try:
                got = wait(b"tell /os play .3 ")
                played.append(b"tell /os play .3 " in got)
            except socket.timeout:
                played.append(False)
            conn.close()

        thread = threading.Thread(target=serve)
        thread.start()
        args = ["-ggs", "-l", "1", "-book-usage", "off", "-ggs-host", "127.0.0.1", "-ggs-port", str(port),
                "-ggs-login", "tester", "-ggs-password", "Pw-1a2b3c4d", "-ggs-open", "1"]
        try:
            out = self.run_edax(args, b"")
        finally:
            thread.join(TIMEOUT)
            server.close()
        self.assertTrue(played and played[0], out)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--cwd", type=Path)
    args, rest = parser.parse_known_args()
    EXECUTABLE = args.executable.resolve()
    DIRECTORY = args.cwd.resolve() if args.cwd else EXECUTABLE.parent
    unittest.main(argv=[__file__] + rest, verbosity=2)
