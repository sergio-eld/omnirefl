"""PRs can proceed without macOS runners that never pick up their jobs."""

from datetime import datetime, timedelta, timezone
import json
import os
import time

from github_artifacts import pages


def wait_for_tests(names, snapshots):
    # The watcher and macOS matrix have the same prerequisites. A rerun can
    # retain earlier successful jobs, so read the latest result for each name.
    pending = names.copy()
    missing = set()
    for now, jobs in snapshots:
        for job in jobs:
            name = job['name']
            if name not in pending:
                continue
            if job['status'] == 'completed':
                if job['conclusion'] != 'success':
                    raise SystemExit(f"{name}: {job['conclusion']}")
                pending.remove(name)
            elif job['status'] == 'queued' and not job.get('runner_id'):
                created = datetime.fromisoformat(job['created_at'].replace('Z', '+00:00'))
                if now - created >= timedelta(minutes=10):
                    missing.add(name)
                    pending.remove(name)
        if not pending:
            return missing
    raise SystemExit('Missing macOS test results')


def snapshots(names):
    path = f"actions/runs/{os.environ['GITHUB_RUN_ID']}/jobs?filter=latest"
    visible_by = datetime.now(timezone.utc) + timedelta(minutes=2)
    while True:
        jobs = list(pages(path, 'jobs'))
        now = datetime.now(timezone.utc)
        unseen = names - {job['name'] for job in jobs}
        if unseen and now >= visible_by:
            raise SystemExit('Missing macOS jobs: ' + ', '.join(sorted(unseen)))
        yield now, jobs
        time.sleep(30)


if __name__ == '__main__':
    names = {f"PR package test / {row['runner']}-{row['arch']}"
             for row in json.loads(os.environ['MACOS'])}
    if not names:
        raise SystemExit('Empty macOS matrix')
    missing = wait_for_tests(names, snapshots(names))
    if missing:
        message = 'Untested after 10 min in queue: ' + ', '.join(sorted(missing))
        print('::warning::' + message)
        with open(os.environ['GITHUB_STEP_SUMMARY'], 'a') as summary:
            print(message, file=summary)
        with open(os.environ['GITHUB_OUTPUT'], 'a') as output:
            rows = sorted(name.removeprefix('PR package test / ') for name in missing)
            print('missing=' + json.dumps(rows), file=output)
