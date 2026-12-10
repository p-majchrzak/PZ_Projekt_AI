
#!/usr/bin/env python3

import argparse
import csv
import math
import os
import re
import subprocess
import sys

from collections import defaultdict
from decimal import Decimal
from pathlib import Path
from statistics import median

import matplotlib

matplotlib.use('Agg')

import matplotlib.pyplot as plt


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
                for field in (
                    'pi',
                    'absolute_error',
                    'time_seconds'
                )
            ):
                raise ValueError(
                    f'Invalid CSV measurement: {key}'
                )

            if float(row['time_seconds']) < 0:
                raise ValueError(
                    f'Negative execution time: {key}'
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

    if (
        int(extract(output, 'Intervals', r'\d+')) != intervals
        or int(extract(output, 'Threads', r'\d+')) != threads
    ):
        raise ValueError(
            'Program reported unexpected configuration.'
        )

    pi = extract(output, 'PI', NUMBER)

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

    return dict(
        intervals=intervals,
        threads=threads,
        pi=pi,
        absolute_error=str(abs(Decimal(pi) - PI)),
        time_seconds=seconds,
        repeat=repeat
    )


def generate_plot(csv_path, plot_path, intervals_list):
    """
    Generate a PNG benchmark chart using median execution times.
    """

    if not csv_path.exists():
        raise FileNotFoundError(
            f'CSV file not found: {csv_path}'
        )

    # Validate the existing CSV file.
    read_completed(csv_path)

    # Group execution times by interval and thread count.
    measurements = defaultdict(list)

    with csv_path.open(newline='', encoding='utf-8') as file:
        reader = csv.DictReader(file)

        for row in reader:
            intervals = int(row['intervals'])
            threads = int(row['threads'])
            seconds = float(row['time_seconds'])

            if intervals in intervals_list and 1 <= threads <= 50:
                measurements[(intervals, threads)].append(seconds)

    if not measurements:
        raise ValueError(
            'No measurements available to generate the plot.'
        )

    # Create the figure and axes.
    fig, ax = plt.subplots(figsize=(12, 7))

    labels = {
        1000: '1 tys. podziałów',
        10000: '10 tys. podziałów',
        100000: '100 tys. podziałów',
        100000000: '100 mln podziałów',
        1000000000: '1 mld podziałów',
        3000000000: '3 mld podziałów'
    }

    markers = ['o', 's', '^']

    # Generate one line for each interval count.
    for index, intervals in enumerate(intervals_list):
        thread_values = list(range(1, 51))

        time_values = [
            median(measurements[(intervals, threads)])
            if measurements[(intervals, threads)]
            else math.nan
            for threads in thread_values
        ]

        if all(math.isnan(value) for value in time_values):
            continue

        ax.plot(
            thread_values,
            time_values,
            label=labels.get(intervals, str(intervals)),
            marker=markers[index % len(markers)],
            markersize=4,
            linewidth=1.8
        )

    # Configure the chart.
    ax.set_title(
        'Czas obliczania liczby π w zależności od liczby wątków',
        fontsize=15,
        fontweight='bold',
        pad=18
    )

    ax.set_xlabel(
        'Liczba wątków',
        fontsize=12
    )

    ax.set_ylabel(
        'Czas wykonywania obliczeń [s]',
        fontsize=12
    )

    ax.set_xlim(1, 50)
    ax.set_ylim(bottom=0)

    ax.set_xticks(
        [1] + list(range(5, 51, 5))
    )

    ax.set_xticks(
        range(1, 51),
        minor=True
    )

    ax.grid(
        True,
        which='major',
        linestyle='--',
        linewidth=0.7,
        alpha=0.6
    )

    ax.grid(
        True,
        which='minor',
        axis='x',
        linestyle=':',
        linewidth=0.4,
        alpha=0.3
    )

    ax.legend(
        title='Liczba podziałów',
        fontsize=10,
        loc='best'
    )

    # Indicate whether all configurations are available.
    complete = all(
        measurements[(intervals, threads)]
        for intervals in intervals_list
        for threads in range(1, 51)
    )

    if not complete:
        fig.text(
            0.5,
            0.015,
            'Wykres zawiera niekompletne dane pomiarowe.',
            ha='center',
            fontsize=9
        )

    fig.tight_layout(
        rect=(0, 0.035 if not complete else 0, 1, 1)
    )

    # Create the output directory if necessary.
    plot_path.parent.mkdir(
        parents=True,
        exist_ok=True
    )

    # Save the chart as a high-resolution PNG file.
    fig.savefig(
        plot_path,
        format='png',
        dpi=300,
        bbox_inches='tight',
        facecolor='white'
    )

    plt.close(fig)

    print(
        f'Plot saved: {plot_path}',
        flush=True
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

    parser.add_argument(
        '--plot-only',
        action='store_true',
        help='Generate PNG from existing CSV without benchmarking'
    )

    args = parser.parse_args()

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

    plot_path = ROOT / 'results' / (
        'benchmark_quick.png'
        if args.quick
        else 'benchmark.png'
    )

    jobs = [
        (n, t, r)
        for n in intervals_list
        for t in range(1, 51)
        for r in range(1, args.repeats + 1)
    ]

    try:
        # Generate the chart without running the C++ program.
        if args.plot_only:
            generate_plot(
                path,
                plot_path,
                intervals_list
            )

            return 0

        # Verify the executable.
        if (
            not EXECUTABLE.is_file()
            or not os.access(EXECUTABLE, os.X_OK)
        ):
            raise OSError(
                f'Executable not found or not executable: {EXECUTABLE}'
            )

        path.parent.mkdir(
            parents=True,
            exist_ok=True
        )

        # Load completed measurements.
        completed = read_completed(path)

        done = sum(
            job in completed for job in jobs
        )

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

            # Execute all measurements sequentially.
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

        # Automatically generate the PNG chart.
        generate_plot(
            path,
            plot_path,
            intervals_list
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
