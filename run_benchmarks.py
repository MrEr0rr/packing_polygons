"""Benchmark Bottom-Left and Backtracking on the supplied JSON test sets.

Expected project layout:
    project/
      packing_api.py
      visualizer.py
      run_benchmarks.py
      packing_benchmarks_inputs/     (or packing_benchmark_inputs/)
        packing_3.json
        packing_5.json
        packing_7.json
        packing_10.json
        packing_15.json
        packing_20.json
        packing_50.json
      build/libpacking.so

Run from the project root:
    python3 run_benchmarks.py

The script writes benchmark_results.csv and one side-by-side PNG comparison
for every input set into benchmark_comparisons/.
"""

from __future__ import annotations

import csv
import multiprocessing as mp
from pathlib import Path
from time import perf_counter
from typing import Any

from matplotlib.figure import Figure

from packing_api import PackingAPI, PackingResult, Placement, load_problem
from visualizer import draw_result


ROOT = Path(__file__).resolve().parent
COUNTS = (3, 5, 7, 10, 15, 20, 50)

DATA_DIR_CANDIDATES = (
    ROOT / "packing_benchmarks_inputs",
    ROOT / "packing_benchmark_inputs",
)
DATA_DIR = next(
    (
        folder
        for folder in DATA_DIR_CANDIDATES
        if folder.is_dir() and any(folder.glob("packing_*.json"))
    ),
    None,
)

RESULTS_CSV = ROOT / "benchmark_results.csv"
IMAGES_DIR = ROOT / "benchmark_comparisons"
TIMEOUT_SECONDS_PER_RUN = 120
REPEATS = 3
IMAGE_DPI = 180
SHOW_GRID = True
SHOW_LABELS = True


def _worker(json_path: str, algorithm: str, connection: Any) -> None:
    """Run one algorithm in a child process so the parent can enforce timeout."""
    try:
        # Input parsing and shared-library loading are deliberately excluded
        # from the measured algorithm time.
        problem = load_problem(json_path)
        api = PackingAPI()

        started_at = perf_counter()
        result = api.run(problem, algorithm)
        elapsed = perf_counter() - started_at

        # Send plain data through the process pipe. The parent reconstructs
        # PackingResult and renders the image outside the measured time.
        connection.send(
            {
                "ok": True,
                "runtime": elapsed,
                "placed_count": result.placed_count,
                "placed_area": result.placed_area,
                "utilization": result.utilization,
                "placements": [
                    None if placement is None else (placement.x, placement.y)
                    for placement in result.placements
                ],
            }
        )
    except BaseException as exc:
        try:
            connection.send(
                {"ok": False, "error": f"{type(exc).__name__}: {exc}"}
            )
        except (BrokenPipeError, EOFError, OSError):
            pass
    finally:
        connection.close()


def run_once(json_path: Path, algorithm: str) -> dict[str, Any]:
    """Run one measurement in a child process; return result or timeout."""
    context = mp.get_context("spawn")
    parent_connection, child_connection = context.Pipe(duplex=False)
    process = context.Process(
        target=_worker,
        args=(str(json_path), algorithm, child_connection),
    )

    process.start()
    child_connection.close()
    process.join(TIMEOUT_SECONDS_PER_RUN)

    if process.is_alive():
        process.terminate()
        process.join()
        parent_connection.close()
        return {"ok": False, "timeout": True}

    if parent_connection.poll():
        result = parent_connection.recv()
    else:
        result = {
            "ok": False,
            "error": f"Worker exited unexpectedly (exit code {process.exitcode}).",
        }

    parent_connection.close()
    return result


def benchmark_algorithm(json_path: Path, algorithm: str) -> dict[str, Any]:
    """Repeat a measurement, average runtime, and stop on failure/timeout."""
    measurements: list[dict[str, Any]] = []

    for repeat_index in range(REPEATS):
        result = run_once(json_path, algorithm)
        if not result.get("ok"):
            result["repeat"] = repeat_index + 1
            return result
        measurements.append(result)

    # Packing is deterministic for a fixed input. Geometry and placements are
    # taken from the first run; only runtime is averaged across repetitions.
    averaged = dict(measurements[0])
    averaged["runtime"] = sum(item["runtime"] for item in measurements) / len(
        measurements
    )
    return averaged


def _make_packing_result(
    algorithm: str,
    measurement: dict[str, Any],
) -> PackingResult:
    """Rebuild the API result object in the parent process for visualizer.py."""
    placements = tuple(
        None if position is None else Placement(x=float(position[0]), y=float(position[1]))
        for position in measurement["placements"]
    )
    return PackingResult(
        algorithm=algorithm,
        placements=placements,
        placed_count=int(measurement["placed_count"]),
        placed_area=float(measurement["placed_area"]),
        utilization=float(measurement["utilization"]),
    )


def save_comparison_png(
    problem: Any,
    polygon_count: int,
    results: dict[str, PackingResult],
    statuses: dict[str, str],
) -> Path:
    """Save both algorithm placements side by side using visualizer.draw_result."""
    IMAGES_DIR.mkdir(parents=True, exist_ok=True)
    output_path = IMAGES_DIR / f"comparison_{polygon_count}.png"

    figure = Figure(figsize=(13, 6.5), dpi=IMAGE_DPI, constrained_layout=True)
    axes = figure.subplots(1, 2)
    figure.suptitle(
        f"Сравнение размещения — {polygon_count} многоугольников",
        fontsize=15,
        fontweight="semibold",
    )

    for axis, algorithm, title in zip(
        axes,
        ("bottom_left", "backtracking"),
        ("Bottom-Left", "Backtracking"),
    ):
        result = results.get(algorithm)
        if result is not None:
            draw_result(
                axis,
                problem,
                result,
                show_grid=SHOW_GRID,
                show_labels=SHOW_LABELS,
            )
        else:
            axis.clear()
            axis.set_facecolor("#fbfcfd")
            axis.set_title(title, fontsize=13, fontweight="semibold", pad=12)
            axis.text(
                0.5,
                0.5,
                statuses.get(algorithm, "Результат отсутствует"),
                transform=axis.transAxes,
                ha="center",
                va="center",
                fontsize=12,
                color="#6b7280",
                wrap=True,
            )
            axis.set_xticks([])
            axis.set_yticks([])
            for spine in axis.spines.values():
                spine.set_color("#d1d5db")

    figure.savefig(
        output_path,
        format="png",
        dpi=IMAGE_DPI,
        bbox_inches="tight",
        facecolor="white",
    )
    figure.clear()
    return output_path.resolve()


def main() -> None:
    if DATA_DIR is None:
        checked = "\n".join(f"  - {path}" for path in DATA_DIR_CANDIDATES)
        raise FileNotFoundError(
            "Не найдена папка с JSON-наборами. Ожидаются файлы packing_3.json, "
            "packing_5.json, packing_7.json и т. д.\nПроверь одну из папок:\n"
            f"{checked}"
        )

    available = [DATA_DIR / f"packing_{count}.json" for count in COUNTS]
    existing_count = sum(path.is_file() for path in available)
    if existing_count == 0:
        raise FileNotFoundError(f"В папке {DATA_DIR} не найдены packing_*.json.")

    print(f"Папка с исходными данными: {DATA_DIR}")
    print(f"Повторов для каждого алгоритма: {REPEATS}")
    print(f"Ограничение времени одного запуска: {TIMEOUT_SECONDS_PER_RUN} с")
    print("Время загрузки JSON и C-библиотеки в измерение не входит.")
    print("Визуализация и сохранение PNG в измерение не входят.\n")

    rows: list[dict[str, Any]] = []
    backtracking_timed_out = False

    for count, json_path in zip(COUNTS, available):
        if not json_path.is_file():
            print(f"ПРОПУСК {count}: не найден файл {json_path.name}\n")
            continue

        print(f"=== {count} многоугольников ===")
        # Loading the problem in the parent process is for drawing only and is
        # not included in either algorithm's timing.
        problem = load_problem(json_path)
        row: dict[str, Any] = {"polygon_count": count}
        plot_results: dict[str, PackingResult] = {}
        plot_statuses: dict[str, str] = {}

        for algorithm, label in (
            ("bottom_left", "Bottom-Left"),
            ("backtracking", "Backtracking"),
        ):
            prefix = algorithm

            if algorithm == "backtracking" and backtracking_timed_out:
                result: dict[str, Any] = {"ok": False, "skipped": True}
            else:
                result = benchmark_algorithm(json_path, algorithm)

            if result.get("ok"):
                row[f"{prefix}_time_s"] = result["runtime"]
                row[f"{prefix}_placed_count"] = result["placed_count"]
                row[f"{prefix}_placed_area"] = result["placed_area"]
                row[f"{prefix}_utilization_percent"] = result["utilization"]
                plot_results[algorithm] = _make_packing_result(algorithm, result)
                plot_statuses[algorithm] = "Результат получен"

                print(
                    f"{label}: {result['runtime']:.6f} с; "
                    f"размещено {result['placed_count']}; "
                    f"площадь {result['placed_area']:.6f}; "
                    f"использование листа {result['utilization']:.2f}%"
                )
            elif result.get("timeout"):
                row[f"{prefix}_time_s"] = (
                    f">{TIMEOUT_SECONDS_PER_RUN} с (тайм-аут)"
                )
                row[f"{prefix}_placed_count"] = ""
                row[f"{prefix}_placed_area"] = ""
                row[f"{prefix}_utilization_percent"] = ""
                plot_statuses[algorithm] = (
                    f"Тайм-аут после {TIMEOUT_SECONDS_PER_RUN} с\n"
                    "Полный перебор не завершён"
                )

                print(
                    f"{label}: тайм-аут после {TIMEOUT_SECONDS_PER_RUN} с "
                    f"(повтор {result.get('repeat', '?')}/{REPEATS})"
                )
                if algorithm == "backtracking":
                    backtracking_timed_out = True
            elif result.get("skipped"):
                row[f"{prefix}_time_s"] = "не запускался (тайм-аут на меньшем наборе)"
                row[f"{prefix}_placed_count"] = ""
                row[f"{prefix}_placed_area"] = ""
                row[f"{prefix}_utilization_percent"] = ""
                plot_statuses[algorithm] = "Не запускался: тайм-аут на меньшем наборе"
                print(f"{label}: пропущен после тайм-аута на меньшем наборе")
            else:
                error = result.get("error", "Неизвестная ошибка дочернего процесса")
                row[f"{prefix}_time_s"] = f"ОШИБКА: {error}"
                row[f"{prefix}_placed_count"] = ""
                row[f"{prefix}_placed_area"] = ""
                row[f"{prefix}_utilization_percent"] = ""
                plot_statuses[algorithm] = f"Ошибка запуска:\n{error}"
                print(f"{label}: ОШИБКА: {error}")

        image_path = save_comparison_png(problem, count, plot_results, plot_statuses)
        print(f"Сравнительное изображение сохранено: {image_path}")

        rows.append(row)
        print()

    columns = [
        "polygon_count",
        "bottom_left_time_s",
        "bottom_left_placed_count",
        "bottom_left_placed_area",
        "bottom_left_utilization_percent",
        "backtracking_time_s",
        "backtracking_placed_count",
        "backtracking_placed_area",
        "backtracking_utilization_percent",
    ]

    with RESULTS_CSV.open("w", newline="", encoding="utf-8-sig") as output_file:
        writer = csv.DictWriter(output_file, fieldnames=columns)
        writer.writeheader()
        writer.writerows(rows)

    print(f"\nРезультаты сохранены в: {RESULTS_CSV}")
    print(f"Сравнительные изображения сохранены в: {IMAGES_DIR}")


if __name__ == "__main__":
    mp.freeze_support()
    main()
