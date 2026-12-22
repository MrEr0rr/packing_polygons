"""Matplotlib rendering and PNG export for polygon-packing results.

This module is intentionally independent from Tkinter.  The GUI can embed the
Figure returned by :func:`create_figure` with ``FigureCanvasTkAgg``, while the
same figure can also be saved to a PNG file with :func:`save_result_png`.

Expected objects are the ``PackingProblem`` and ``PackingResult`` dataclasses
from ``packing_api.py``.
"""

from __future__ import annotations

import math
from pathlib import Path
from typing import Mapping

from matplotlib import colormaps
from matplotlib.axes import Axes
from matplotlib.figure import Figure
from matplotlib.patches import Polygon as PolygonPatch
from matplotlib.patches import Rectangle

from packing_api import PackingProblem, PackingResult


_ALGORITHM_TITLES = {
    "bottom_left": "Bottom-Left",
    "backtracking": "Backtracking",
}


def _validate_inputs(problem: PackingProblem, result: PackingResult) -> None:
    """Validate that the problem and result can be drawn together."""
    if not isinstance(problem, PackingProblem):
        raise TypeError("problem должен иметь тип PackingProblem.")
    if not isinstance(result, PackingResult):
        raise TypeError("result должен иметь тип PackingResult.")
    if len(result.placements) != len(problem.polygons):
        raise ValueError(
            "Количество записей размещения не совпадает с количеством деталей."
        )
    if not math.isfinite(problem.sheet_width) or problem.sheet_width <= 0:
        raise ValueError("Ширина листа должна быть положительным конечным числом.")
    if not math.isfinite(problem.sheet_height) or problem.sheet_height <= 0:
        raise ValueError("Высота листа должна быть положительным конечным числом.")

    for polygon_index, polygon in enumerate(problem.polygons):
        if len(polygon.vertices) < 3:
            raise ValueError(
                f"У детали {polygon_index + 1} меньше трёх вершин."
            )
        for vertex_index, (x, y) in enumerate(polygon.vertices):
            if not math.isfinite(x) or not math.isfinite(y):
                raise ValueError(
                    f"Неконечная координата у детали {polygon_index + 1}, "
                    f"вершина {vertex_index + 1}."
                )

    for polygon_index, placement in enumerate(result.placements):
        if placement is not None and (
            not math.isfinite(placement.x) or not math.isfinite(placement.y)
        ):
            raise ValueError(
                f"Некорректное смещение детали {polygon_index + 1}."
            )


def _point_in_polygon(x: float, y: float, vertices: tuple[tuple[float, float], ...]) -> bool:
    """Return whether a point lies inside a simple polygon (ray casting)."""
    inside = False
    vertex_count = len(vertices)
    previous_index = vertex_count - 1

    for current_index in range(vertex_count):
        x1, y1 = vertices[previous_index]
        x2, y2 = vertices[current_index]
        crosses_scanline = (y1 > y) != (y2 > y)
        if crosses_scanline:
            intersection_x = x1 + (y - y1) * (x2 - x1) / (y2 - y1)
            if x < intersection_x:
                inside = not inside
        previous_index = current_index

    return inside


def _label_position(
    vertices: tuple[tuple[float, float], ...],
) -> tuple[float, float]:
    """Find a useful interior position for a polygon number label.

    The area centroid is preferred.  For a concave polygon whose centroid is
    outside the shape, a scanline search finds the midpoint of a wide interior
    interval instead.
    """
    twice_signed_area = 0.0
    centroid_x_sum = 0.0
    centroid_y_sum = 0.0

    for index, (x1, y1) in enumerate(vertices):
        x2, y2 = vertices[(index + 1) % len(vertices)]
        cross = x1 * y2 - x2 * y1
        twice_signed_area += cross
        centroid_x_sum += (x1 + x2) * cross
        centroid_y_sum += (y1 + y2) * cross

    if abs(twice_signed_area) > 1e-14:
        centroid = (
            centroid_x_sum / (3.0 * twice_signed_area),
            centroid_y_sum / (3.0 * twice_signed_area),
        )
        if _point_in_polygon(centroid[0], centroid[1], vertices):
            return centroid

    min_y = min(point[1] for point in vertices)
    max_y = max(point[1] for point in vertices)
    best_position: tuple[float, float] | None = None
    best_width = -1.0

    # Use interior scanlines away from vertices to avoid ambiguous crossings.
    for sample_index in range(1, 40):
        scan_y = min_y + (max_y - min_y) * sample_index / 40.0
        intersections: list[float] = []

        for index, (x1, y1) in enumerate(vertices):
            x2, y2 = vertices[(index + 1) % len(vertices)]
            if (y1 <= scan_y < y2) or (y2 <= scan_y < y1):
                intersections.append(
                    x1 + (scan_y - y1) * (x2 - x1) / (y2 - y1)
                )

        intersections.sort()
        for intersection_index in range(0, len(intersections) - 1, 2):
            left_x = intersections[intersection_index]
            right_x = intersections[intersection_index + 1]
            interval_width = right_x - left_x
            if interval_width > best_width:
                best_width = interval_width
                best_position = ((left_x + right_x) / 2.0, scan_y)

    if best_position is not None:
        return best_position

    # Degenerate/thin cases are normally rejected by the C library.  This is
    # only a defensive fallback for rendering labels.
    return (
        sum(point[0] for point in vertices) / len(vertices),
        sum(point[1] for point in vertices) / len(vertices),
    )


def _add_grid(ax: Axes, problem: PackingProblem, max_lines: int = 80) -> None:
    """Draw a faint placement grid when it would not make the plot too dense."""
    x_count = math.floor(problem.sheet_width / problem.grid_dx)
    y_count = math.floor(problem.sheet_height / problem.grid_dy)

    if 0 < x_count <= max_lines:
        x_ticks = [step * problem.grid_dx for step in range(x_count + 1)]
        ax.set_xticks(x_ticks, minor=True)
    if 0 < y_count <= max_lines:
        y_ticks = [step * problem.grid_dy for step in range(y_count + 1)]
        ax.set_yticks(y_ticks, minor=True)

    ax.grid(
        which="minor",
        color="#dfe5eb",
        linewidth=0.55,
        linestyle="-",
        zorder=1,
    )


def draw_result(
    ax: Axes,
    problem: PackingProblem,
    result: PackingResult,
    *,
    show_grid: bool = True,
    show_labels: bool = True,
) -> Axes:
    """Draw one algorithm result into an existing Matplotlib Axes."""
    _validate_inputs(problem, result)
    ax.clear()

    sheet_width = problem.sheet_width
    sheet_height = problem.sheet_height

    ax.set_facecolor("white")
    ax.add_patch(
        Rectangle(
            (0.0, 0.0),
            sheet_width,
            sheet_height,
            facecolor="#fbfcfd",
            edgecolor="#263238",
            linewidth=1.8,
            zorder=0,
        )
    )

    if show_grid:
        _add_grid(ax, problem)

    color_map = colormaps["tab20"]
    for polygon_index, (polygon, placement) in enumerate(
        zip(problem.polygons, result.placements)
    ):
        if placement is None:
            continue

        shifted_vertices = tuple(
            (x + placement.x, y + placement.y)
            for x, y in polygon.vertices
        )
        color = color_map(polygon_index % 20)
        ax.add_patch(
            PolygonPatch(
                shifted_vertices,
                closed=True,
                facecolor=color,
                edgecolor="#263238",
                linewidth=1.15,
                alpha=0.78,
                joinstyle="round",
                zorder=2,
            )
        )

        if show_labels:
            label_x, label_y = _label_position(shifted_vertices)
            ax.text(
                label_x,
                label_y,
                str(polygon_index + 1),
                ha="center",
                va="center",
                fontsize=9,
                fontweight="bold",
                color="#17212b",
                zorder=3,
                bbox={
                    "boxstyle": "circle,pad=0.22",
                    "facecolor": "white",
                    "edgecolor": "none",
                    "alpha": 0.78,
                },
            )

    algorithm_title = _ALGORITHM_TITLES.get(
        result.algorithm, result.algorithm.replace("_", " ").title()
    )
    ax.set_title(algorithm_title, fontsize=13, fontweight="semibold", pad=12)
    ax.set_xlabel("X", fontsize=10)
    ax.set_ylabel("Y", fontsize=10)
    ax.set_xlim(0.0, sheet_width)
    ax.set_ylim(0.0, sheet_height)
    ax.set_aspect("equal", adjustable="box")
    ax.set_axisbelow(True)
    ax.tick_params(axis="both", labelsize=8)

    ax.text(
        0.5,
        -0.14,
        (
            f"Размещено: {result.placed_count}/{len(problem.polygons)}   ·   "
            f"Площадь: {result.placed_area:.2f}   ·   "
            f"Заполнение: {result.utilization:.2f}%"
        ),
        transform=ax.transAxes,
        ha="center",
        va="top",
        fontsize=9,
        color="#374151",
    )

    skipped_indices = result.skipped_indices
    if skipped_indices:
        skipped_labels = [str(index + 1) for index in skipped_indices[:8]]
        skipped_text = ", ".join(skipped_labels)
        if len(skipped_indices) > len(skipped_labels):
            skipped_text += f" и ещё {len(skipped_indices) - len(skipped_labels)}"
        skipped_text = f"Не размещены: {skipped_text}"
    else:
        skipped_text = "Все детали размещены"

    ax.text(
        0.5,
        -0.20,
        skipped_text,
        transform=ax.transAxes,
        ha="center",
        va="top",
        fontsize=8,
        color="#6b7280",
    )

    return ax


def create_figure(
    problem: PackingProblem,
    result: PackingResult,
    *,
    figsize: tuple[float, float] = (7.0, 6.0),
    dpi: int = 120,
    show_grid: bool = True,
    show_labels: bool = True,
) -> Figure:
    """Create and return a Matplotlib Figure for a packing result."""
    figure = Figure(figsize=figsize, dpi=dpi, constrained_layout=True)
    axes = figure.add_subplot(1, 1, 1)
    draw_result(
        axes,
        problem,
        result,
        show_grid=show_grid,
        show_labels=show_labels,
    )
    return figure


def save_result_png(
    problem: PackingProblem,
    result: PackingResult,
    path: str | Path,
    *,
    dpi: int = 200,
    show_grid: bool = True,
    show_labels: bool = True,
) -> Path:
    """Render a result and save it as a PNG image.

    The parent directory is created automatically.  If ``path`` has another
    extension, it is replaced with ``.png``.
    """
    output_path = Path(path).expanduser()
    if output_path.suffix.lower() != ".png":
        output_path = output_path.with_suffix(".png")
    output_path.parent.mkdir(parents=True, exist_ok=True)

    figure = create_figure(
        problem,
        result,
        dpi=min(dpi, 300),
        show_grid=show_grid,
        show_labels=show_labels,
    )
    figure.savefig(
        output_path,
        format="png",
        dpi=dpi,
        bbox_inches="tight",
        facecolor="white",
    )
    figure.clear()
    return output_path.resolve()


def save_both_results_png(
    problem: PackingProblem,
    results: Mapping[str, PackingResult],
    directory: str | Path,
    *,
    dpi: int = 200,
    show_grid: bool = True,
    show_labels: bool = True,
) -> dict[str, Path]:
    """Save Bottom-Left and Backtracking results as separate PNG files."""
    output_directory = Path(directory).expanduser()
    output_directory.mkdir(parents=True, exist_ok=True)

    saved_paths: dict[str, Path] = {}
    for result_name, result in results.items():
        if result.algorithm not in _ALGORITHM_TITLES:
            raise ValueError(
                f"Неизвестный алгоритм в результате: {result.algorithm!r}."
            )
        filename = f"{result.algorithm}.png"
        saved_paths[result.algorithm] = save_result_png(
            problem,
            result,
            output_directory / filename,
            dpi=dpi,
            show_grid=show_grid,
            show_labels=show_labels,
        )

    return saved_paths


__all__ = [
    "create_figure",
    "draw_result",
    "save_both_results_png",
    "save_result_png",
]
