#!/usr/bin/env python3
"""Delete old GitHub Actions workflow runs.

Deleting a run is permanent and takes its logs and artifacts with it. Files
attached to GitHub Releases are not affected. Nothing is deleted unless
--delete is given.

Policy (age is counted from when the run was created):
  release.yaml            successful runs are kept; others after 30 days
  auto_rerun.yaml         skipped runs after 1 day; others after 30 days
  roadmap.yaml            after 3 days; failures after 30 days
  everything else         after 30 days, cancelled or skipped after 7, but the
                          newest 10 runs of each workflow are always kept
Runs that have not completed are never touched.

Needs the `gh` command, authenticated; set GH_REPO to choose the repository.

Usage: prune_workflow_runs.py [--delete] [--max-deletes N]
"""

import argparse
import collections
import datetime
import json
import subprocess
import sys

KEEP_NEWEST = 10


def gh(*args):
    return subprocess.run(
        ['gh', *args], check=True, capture_output=True, text=True
    ).stdout


def list_runs():
    out = gh(
        'api', '--paginate', 'repos/{owner}/{repo}/actions/runs?per_page=100',
        '--jq', '.workflow_runs[] | {id, path, status, conclusion, created_at}',
    )
    return [json.loads(line) for line in out.splitlines() if line]


def workflow_of(run):
    # The path may carry a ref suffix: ".github/workflows/x.yaml@refs/...".
    return run['path'].split('@')[0].rsplit('/', 1)[-1]


def select(runs, now):
    """Returns the runs the policy says to delete, oldest first."""
    newer = collections.Counter()  # completed runs seen per workflow
    doomed = []
    for run in sorted(runs, key=lambda r: r['created_at'], reverse=True):
        if run['status'] != 'completed':
            continue
        workflow = workflow_of(run)
        newer[workflow] += 1
        created = datetime.datetime.fromisoformat(
            run['created_at'].replace('Z', '+00:00'))
        age = now - created
        conclusion = run['conclusion']

        def older_than(days):
            return age > datetime.timedelta(days=days)

        if workflow == 'release.yaml':
            delete = conclusion != 'success' and older_than(30)
        elif workflow == 'auto_rerun.yaml':
            delete = older_than(1 if conclusion == 'skipped' else 30)
        elif workflow == 'roadmap.yaml':
            delete = older_than(30 if conclusion == 'failure' else 3)
        else:
            limit = 7 if conclusion in ('cancelled', 'skipped') else 30
            delete = newer[workflow] > KEEP_NEWEST and older_than(limit)
        if delete:
            doomed.append(run)
    doomed.reverse()
    return doomed


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--delete', action='store_true',
                        help='really delete; the default only reports')
    # The workflow token allows 1000 API requests an hour per repository.
    parser.add_argument('--max-deletes', type=int, default=800)
    args = parser.parse_args()

    runs = list_runs()
    doomed = select(runs, datetime.datetime.now(datetime.timezone.utc))
    total = collections.Counter(map(workflow_of, runs))
    selected = collections.Counter(map(workflow_of, doomed))
    print(f'{"workflow":28}{"runs":>7}{"delete":>8}{"keep":>7}')
    for workflow, count in total.most_common():
        print(f'{workflow:28}{count:7}{selected[workflow]:8}'
              f'{count - selected[workflow]:7}')
    print(f'{"all":28}{len(runs):7}{len(doomed):8}{len(runs) - len(doomed):7}')

    batch = doomed[:args.max_deletes]
    if not args.delete:
        print(f'\nDry run: nothing deleted. With --delete, {len(batch)} runs '
              'would go now, oldest first.')
        return 0

    failed = 0
    for done, run in enumerate(batch, 1):
        try:
            gh('api', '-X', 'DELETE',
               f'repos/{{owner}}/{{repo}}/actions/runs/{run["id"]}')
        except subprocess.CalledProcessError as error:
            failed += 1
            print(f'run {run["id"]}: {error.stderr.strip()}', file=sys.stderr)
            if failed >= 10:
                print(f'Too many failures; stopped after {done} attempts.',
                      file=sys.stderr)
                break
    print(f'\nDeleted {done - failed if batch else 0} runs; {failed} failed; '
          f'{len(doomed) - len(batch)} left for next time.')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
