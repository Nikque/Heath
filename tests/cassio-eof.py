"""Check that Cassio exits after EOF, including an unterminated final line, and that a position searched again (another
window or level, a pass, the end of a game) is told with bounds that hold its score.

Run with Python 3, passing an Edax executable and optionally --cwd for eval.dat.
"""

import argparse
from pathlib import Path
import re
import subprocess
import unittest


class CassioEOF(unittest.TestCase):
    def check_input(self, data):
        result = subprocess.run(
            [str(EXECUTABLE), "-n", "1", "-h", "10", "-cassio"],
            input=data,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            cwd=DIRECTORY,
            timeout=5,
        )
        self.assertEqual(result.returncode, 0, result.stdout.decode(errors="replace"))
        self.assertNotIn(b"WARNING: ThreadSanitizer:", result.stdout)
        self.assertNotIn(b"ERROR: AddressSanitizer:", result.stdout)
        self.assertNotIn(b"runtime error:", result.stdout)
        self.assertIn(b"bye bye.", result.stdout)
        return result.stdout

    def test_empty_input(self):
        self.check_input(b"")

    def test_init_newline(self):
        self.assertIn(b"ready.", self.check_input(b"ENGINE-PROTOCOL init\n"))

    def test_init_without_newline(self):
        self.assertIn(b"ready.", self.check_input(b"ENGINE-PROTOCOL init"))

    def test_unqueued_command_without_newline(self):
        self.check_input(b"ENGINE-PROTOCOL init\nENGINE-PROTOCOL get-search-infos")

    def test_unknown_protocol_without_newline(self):
        self.assertIn(b"ERROR: Unknown protocol", self.check_input(b"OTHER init"))

    def test_quit_without_newline(self):
        self.check_input(b"ENGINE-PROTOCOL init\nENGINE-PROTOCOL quit")

    def test_quit_newline(self):
        self.check_input(b"ENGINE-PROTOCOL init\nENGINE-PROTOCOL quit\n")

    # positions (the last letter is the player on turn), and their scores at 100%
    PASSES = {
        "OX--X-X-OOXXXXXXOOOXXXX-OOOXXXX-XXXOOXXX--XXOXXX-X-XXXXXX----X--X": -52,
        "X----OOO-XX-XXXXOXXXXOX-OXXXXXX-OXXOOX-XOOXXXXXXOOXXX---OOXX----X": -52,
    }
    MOVES = {"XOX---OXXOOXX-X-XOOXXXOO--OXXXOOOOOOXXOO-O-OOX-O-OOXOO----X-XO--X": 30}
    GAME_OVER = {"X" * 40 + "O" * 24 + "X": 16}

    def search(self, commands):
        """The (move, depth, precision, lower, upper) told for each search."""
        text = "".join(f"ENGINE-PROTOCOL {line}\n" for line in ["init", *commands])
        found = re.findall(
            rb"move (\S+), depth (\d+), @(\d+)%, [BW]([+-]\d+)\.00 <= v <= [BW]([+-]\d+)\.00",
            self.check_input(text.encode()),
        )
        self.assertEqual(len(found), len(commands))
        return [(move.decode(), *map(int, rest)) for move, *rest in found]

    def test_search_again(self):
        for position, score in {**self.PASSES, **self.MOVES, **self.GAME_OVER}.items():
            windows = [(score + d, score + d + 1) for d in (6, -7, 20)] + [(score - 3, score + 3), (-64, 64)]
            windows = [(max(-64, low), min(64, high)) for low, high in windows]
            exact = [f"endgame-search {position} {low} {high} 100" for low, high in windows if low < high]
            other = f"midgame-search {next(iter(self.MOVES))} -64 64 4 73"
            for name, commands in (
                ("windows", exact),
                ("solved before", [exact[-1], *exact]),
                ("searched at a low level before", [f"midgame-search {position} -64 64 6 73", other, *exact]),
            ):
                with self.subTest(position=position, case=name):
                    for command, result in zip(commands, self.search(commands)):
                        if command.startswith("endgame"):
                            self.assertEqual(result[2], 100, command)
                            self.assertLessEqual(result[3], score, command)
                            self.assertGreaterEqual(result[4], score, command)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--cwd", type=Path)
    args = parser.parse_args()
    EXECUTABLE = args.executable.resolve()
    DIRECTORY = args.cwd.resolve() if args.cwd else EXECUTABLE.parent
    unittest.main(argv=[__file__], verbosity=2)
