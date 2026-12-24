"""PR queue decisions from GitHub Actions workflow job snapshots."""

from datetime import datetime, timedelta, timezone
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from macos_pickup import wait_for_tests


class MacosPickup(unittest.TestCase):
    def test_only_unassigned_jobs_time_out(self):
        start = datetime.now(timezone.utc)
        queued = dict(name='arm', status='queued', created_at=start.isoformat())
        running = dict(queued, status='in_progress', runner_id=7)
        success = dict(running, status='completed', conclusion='success')
        deadline = start + timedelta(minutes=10)

        self.assertEqual({'arm'}, wait_for_tests({'arm'}, [(deadline, [queued])]))
        self.assertEqual(set(), wait_for_tests({'arm'}, [
            (deadline - timedelta(seconds=1), [queued]),
            (deadline, [success])]))
        for assigned in (running, dict(queued, runner_id=7)):
            with self.subTest(assigned=assigned), self.assertRaisesRegex(SystemExit, 'arm: failure'):
                wait_for_tests({'arm'}, [
                    (deadline, [assigned]),
                    (deadline + timedelta(minutes=5), [dict(success, conclusion='failure')])])
