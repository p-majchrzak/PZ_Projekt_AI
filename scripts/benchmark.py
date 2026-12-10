
#!/usr/bin/env python3

import argparse
import csv
import math
import os
import re
import subprocess
import sys

from decimal import Decimal
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
EXECUTABLE = ROOT / 'build' / 'PiCalculator'

PI = Decimal(
    '3.14159265358979323846264338327950288419716939937510'
)

FIELDS = [
    'intervals',
    'threads',
    'pi',
    'absolute_error',
    'time_seconds',
    'repeat'
]

NUMBER = r'[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?'


def positive_int(value):
    number = int(value)

    if number < 1:
        raise argparse.ArgumentTypeError(
            'Expected a positive integer.'
        )

    return number


def read_completed(path):
    completed = set()

    if not path.exists() or path.stat().st_size == 0:
        return completed

    with path.open(newline='', encoding='utf-8') as file:
        reader = csv.DictReader(file)

        if reader.fieldnames != FIELDS:
            raise ValueError(
                f'Unexpected CSV header in {path}'
            )

        for row in reader:
            if None in row or any(
                not row.get(field) for field in FIELDS
            ):
                raise ValueError(
                    'Incomplete CSV row; repair it before resuming.'
                )

            key = tuple(
                int(row[field])
                for field in ('intervals', 'threads', 'repeat')
            )

            if key in completed:
                raise ValueError(
                    f'Duplicate CSV measurement: {key}'
                )

            if not all(
                math.isfinite(float(row[field]))
                for field in ('pi', 'absolute_error', 'time_seconds')
            ):
                raise ValueError(
                    f'Invalid CSV measurement: {key}'
                )

            completed.add(key)

    return completed


def extract(output, label, pattern):
    matches = re.findall(
        rf'^{label}:\s*({pattern})[ \t]*$',
        output,
        re.MULTILINE
    )

    if len(matches) != 1:
        raise ValueError(
            f'Missing or ambiguous {label} in output: {output!r}'
        )

    return matches[0]


def measure(intervals, threads, repeat, timeout):
    # Execute the C++ program and wait for its completion.
    result = subprocess.run(
        [
            str(EXECUTABLE),
            str(intervals),
            str(threads)
        ],
        capture_output=True,
        text=True,
        check=True,
        timeout=timeout
    )

    output = result.stdout

    # Verify the reported configuration.
    if (
        int(extract(output, 'Intervals', r'\d+')) != intervals
        or int(extract(output, 'Threads', r'\d+')) != threads
    ):
        raise ValueError(
            'Program reported unexpected configuration.'
        )

    # Extract the calculated PI value.
    pi = extract(output, 'PI', NUMBER)

    # Extract execution time reported by the C++ program.
    times = re.findall(
        rf'^Time:[ \t]*({NUMBER})[ \t]+s[ \t]*$',
        output,
        re.MULTILINE
    )

    if len(times) != 1:
        raise ValueError(
            f'Missing or ambiguous Time in output: {output!r}'
        )

    seconds = times[0]

    if (
        not math.isfinite(float(pi))
        or not math.isfinite(float(seconds))
        or float(seconds) < 0
    ):
        raise ValueError('Invalid numerical result.')

    # Calculate the absolute error.
    return dict(
        intervals=intervals,
        threads=threads,
        pi=pi,
        absolute_error=str(abs(Decimal(pi) - PI)),
        time_seconds=seconds,
        repeat=repeat
    )


def main():
    parser = argparse.ArgumentParser(
        description='Sequential PI benchmark'
    )

    parser.add_argument(
        '--quick',
        action='store_true',
        help='Use smaller interval counts and a separate CSV'
    )

    parser.add_argument(
        '--repeats',
        type=positive_int,
        default=1
    )

    parser.add_argument(
        '--timeout',
        type=positive_int,
        default=None,
        help='Optional timeout per run in seconds'
    )

    args = parser.parse_args()

    # Select benchmark configuration.
    intervals_list = (
        [1000, 10000, 100000]
        if args.quick
        else [100000000, 1000000000, 3000000000]
    )

    path = ROOT / 'results' / (
        'results_quick.csv'
        if args.quick
        else 'results.csv'
    )

    # Generate all benchmark configurations.
    jobs = [
        (n, t, r)
        for n in intervals_list
        for t in range(1, 51)
        for r in range(1, args.repeats + 1)
    ]

    try:
        # Verify that the executable is available.
        if (
            not EXECUTABLE.is_file()
            or not os.access(EXECUTABLE, os.X_OK)
        ):
            raise OSError(
                f'Executable not found or not executable: {EXECUTABLE}'
            )

        path.parent.mkdir(parents=True, exist_ok=True)

        # Load previously completed measurements.
        completed = read_completed(path)

        done = sum(job in completed for job in jobs)

        print(
            f'Resuming: {done}/{len(jobs)} measurements already saved.',
            flush=True
        )

        new_file = (
            not path.exists()
            or path.stat().st_size == 0
        )

        with path.open(
            'a',
            newline='',
            encoding='utf-8'
        ) as file:

            writer = csv.DictWriter(
                file,
                fieldnames=FIELDS
            )

            if new_file:
                writer.writeheader()
                file.flush()
                os.fsync(file.fileno())

            # Execute measurements sequentially.
            for n, t, r in jobs:

                if (n, t, r) in completed:
                    continue

                print(
                    f'[{done + 1}/{len(jobs)}] '
                    f'intervals={n}, threads={t}, repeat={r}',
                    flush=True
                )

                row = measure(
                    n,
                    t,
                    r,
                    args.timeout
                )

                # Save each result immediately.
                writer.writerow(row)

                file.flush()
                os.fsync(file.fileno())

                done += 1

                print(
                    f'  PI={row["pi"]}, '
                    f'error={row["absolute_error"]}, '
                    f'time={row["time_seconds"]} s',
                    flush=True
                )

        print(
            f'Completed {done}/{len(jobs)}. Results: {path}'
        )

        return 0

    except KeyboardInterrupt:
        print(
            '\nInterrupted. Restart with the same options to resume.',
            file=sys.stderr
        )

        return 130

    except subprocess.CalledProcessError as error:
        print(
            f'Program failed ({error.returncode}): {error.stderr}',
            file=sys.stderr
        )

    except (
        OSError,
        ValueError,
        subprocess.TimeoutExpired
    ) as error:

        print(
            f'Error: {error}',
            file=sys.stderr
        )

    return 1


if __name__ == '__main__':
    sys.exit(main())
