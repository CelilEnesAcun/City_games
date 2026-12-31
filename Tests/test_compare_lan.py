"""Run with python3 -B -m unittest discover -s Tests -p 'test_*.py'."""

from pathlib import Path
import unittest
from tempfile import TemporaryDirectory
from unittest.mock import patch
from contextlib import redirect_stdout, redirect_stderr
from io import StringIO

from Scripts.compare_lan import compare, parse_report, main

EVIDENCE = Path(__file__).resolve().parents[1] / "Docs" / "Evidence"
HOST = (EVIDENCE / "cu10-lan-host-log.txt").read_text(encoding="utf-8-sig")
CLIENT = (EVIDENCE / "cu10-lan-client-log.txt").read_text(encoding="utf-8-sig")


class LanReportTests(unittest.TestCase):
    def test_checked_in_reports(self):
        host = parse_report(HOST)
        self.assertEqual(len(host[0]), 3)
        self.assertIsNone(compare(host, parse_report(CLIENT.replace("\n", "\r\n"))))
        five = (EVIDENCE / "cu10-5player-endgame-log.txt").read_text(encoding="utf-8-sig")
        self.assertEqual(len(parse_report(five)[0]), 12)

    def test_standings(self):
        text = (EVIDENCE / "cu10-5player-endgame-log.txt").read_text(encoding="utf-8-sig")
        full = parse_report(text)
        self.assertIsNone(compare(full, parse_report(text)))
        bare = parse_report(text.split("--- ACityHud")[0])
        self.assertIn("eksik", compare(full, bare))
        changed = text.replace("#3 P1", "#3 P3").replace("#4 P3", "#4 P1")
        self.assertEqual(compare(full, parse_report(changed)), "Sıralama #3 farklı")
        for bad in (text.split("#5 P4")[0], text.replace("#2 P2", "#2 P0"),
                    text.replace("WinnerPlayerId=0", "WinnerPlayerId=2")):
            with self.assertRaises(ValueError):
                parse_report(bad)

    def test_four_clients(self):
        text = (EVIDENCE / "cu10-5player-endgame-log.txt").read_text(encoding="utf-8-sig")
        with TemporaryDirectory() as temp, redirect_stdout(StringIO()) as out, redirect_stderr(StringIO()):
            files = [Path(temp) / str(i) for i in range(5)]
            for path in files:
                path.write_text(text, encoding="utf-8")
            args = ["compare_lan", *map(str, files)]
            with patch("sys.argv", args):
                self.assertEqual(main(), 0)
                files[4].write_text(text.replace("#5 P4 [Mert]", "#5 P4 [Private]"), encoding="utf-8")
                self.assertEqual(main(), 1)
                self.assertIn("İstemci 4 · Sıralama #5", out.getvalue())
                self.assertNotIn("Private", out.getvalue())
            for invalid in (args + [args[1]], args[:3] + [args[1]]):
                with patch("sys.argv", invalid):
                    self.assertEqual(main(), 2)

    def test_first_divergence_before_summary(self):
        other = CLIENT.replace("Bakiye=652", "Bakiye=651").replace("P1@3:$488", "P1@3:$487")
        self.assertEqual(compare(parse_report(HOST), parse_report(other)),
                         "Tur 2 · P1 bakiye (host=488, client=487)")

    def test_owner_and_position(self):
        for before, after, detail in [
            ("Owners=[-1,-1,-1,0,", "Owners=[-1,-1,-1,1,", "kare 3 sahibi"),
            ("P0@3:$440", "P0@4:$440", "P0 kare"),
            ("Zar=(1,2)", "Zar=(1,3)", "zar"),
        ]:
            with self.subTest(field=detail):
                result = compare(parse_report(HOST), parse_report(CLIENT.replace(before, after, 1)))
                self.assertIn("Tur 1 · " + detail, result)

    def test_final_state_and_shorter_report(self):
        host = parse_report(HOST)
        other = parse_report(CLIENT.replace("AktifOyuncu: 1", "AktifOyuncu: 0"))
        self.assertIn("özetleri farklı", compare(host, other))
        short = CLIENT.split("Tur 3 |")[0].replace("Tur: 3/40", "Tur: 2/40")
        self.assertIn("Tur 3 eksik", compare(host, parse_report(short)))

    def test_incomplete_or_malformed_reports_fail_closed(self):
        for bad in ("", HOST.split("Tur 3 |")[0], HOST.replace("Tur 2 |", "Tur 3 |"),
                    HOST.replace("Owners=[-1,", "Owners=["), HOST.replace("P0@3", "P1@3"),
                    HOST.replace("Tur: 3/40", "Tur: 0/40")):
            with self.assertRaises(ValueError):
                parse_report(bad)
