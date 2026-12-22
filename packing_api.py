"""Python ctypes wrapper for the polygon-packing C library.

Expected JSON format::

    {
      "sheet": {"width": 6, "height": 4},
      "grid": {"dx": 1, "dy": 1},
      "polygons": [
        {"name": "Square", "vertices": [[0, 0], [2, 0], [2, 2], [0, 2]]}
      ]
    }

The C library performs all geometry checks and packing. This module only
loads input data, marshals flat arrays for ctypes, and converts the result
into Python dataclasses suitable for the GUI and Matplotlib visualizer.
"""

from __future__ import annotations

import ctypes
import json
import math
import os
import sys
import threading
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Literal

Algorithm = Literal["bottom_left", "backtracking"]
Point2D = tuple[float, float]

PACKING_OK = 0
PACKING_ERR_NO_MEM = 1
PACKING_ERR_INVALID_ARG = 2
PACKING_ERR_DEGENERATE_POLYGON = 3
PACKING_ERR_INVALID_GEOMETRY = 4

PACKING_ALGORITHM_BOTTOM_LEFT = 0
PACKING_ALGORITHM_BACKTRACKING = 1

_STATUS_MESSAGES = {
    PACKING_ERR_NO_MEM: "Недостаточно памяти или ошибка выделения памяти.",
    PACKING_ERR_INVALID_ARG: "Передан некорректный аргумент.",
    PACKING_ERR_DEGENERATE_POLYGON: "Обнаружен вырожденный многоугольник.",
    PACKING_ERR_INVALID_GEOMETRY: "Обнаружена некорректная геометрия.",
}

# packing_status — глобальная переменная C-библиотеки. Все вызовы API
# сериализуются, чтобы параллельные запуски не перезаписывали общий статус.
_API_CALL_LOCK = threading.Lock()


class PackingAPIError(RuntimeError):
    """Ошибка, возвращённая C-библиотекой или возникшая при её загрузке."""

    def __init__(self, status: int, message: str | None = None) -> None:
        self.status = status
        description = message or _STATUS_MESSAGES.get(
            status, f"Неизвестный код ошибки библиотеки: {status}."
        )
        super().__init__(f"Ошибка библиотеки (код {status}): {description}")


@dataclass(frozen=True)
class PolygonInput:
    """Один простой многоугольник в исходной системе координат."""

    name: str
    vertices: tuple[Point2D, ...]


@dataclass(frozen=True)
class PackingProblem:
    """Исходные данные задачи размещения."""

    sheet_width: float
    sheet_height: float
    grid_dx: float
    grid_dy: float
    polygons: tuple[PolygonInput, ...]


@dataclass(frozen=True)
class Placement:
    """Смещение исходного многоугольника относительно листа."""

    x: float
    y: float


@dataclass(frozen=True)
class PackingResult:
    """Результат одного запуска алгоритма.

    placements индексируется исходным номером детали. Значение None
    означает, что соответствующий многоугольник не был размещён.
    """

    algorithm: Algorithm
    placements: tuple[Placement | None, ...]
    placed_count: int
    placed_area: float
    utilization: float

    @property
    def skipped_indices(self) -> tuple[int, ...]:
        """Исходные индексы деталей, которые не удалось разместить."""
        return tuple(
            index for index, placement in enumerate(self.placements)
            if placement is None
        )


@dataclass(frozen=True)
class _CtypesFunctions:
    run: Any


def _as_finite_float(value: Any, field_name: str) -> float:
    """Convert a JSON number to float and reject booleans/non-finite values."""
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        raise ValueError(f"Поле «{field_name}» должно быть числом.")

    result = float(value)
    if not math.isfinite(result):
        raise ValueError(f"Поле «{field_name}» должно быть конечным числом.")
    return result


def problem_from_dict(data: dict[str, Any]) -> PackingProblem:
    """Create a validated PackingProblem from a dictionary (for JSON input)."""
    if not isinstance(data, dict):
        raise ValueError("Корневой элемент JSON должен быть объектом.")

    sheet_data = data.get("sheet")
    grid_data = data.get("grid")
    polygon_data = data.get("polygons")

    if not isinstance(sheet_data, dict):
        raise ValueError("В JSON отсутствует объект «sheet».")
    if not isinstance(grid_data, dict):
        raise ValueError("В JSON отсутствует объект «grid».")
    if not isinstance(polygon_data, list):
        raise ValueError("Поле «polygons» должно быть массивом.")

    sheet_width = _as_finite_float(sheet_data.get("width"), "sheet.width")
    sheet_height = _as_finite_float(sheet_data.get("height"), "sheet.height")
    grid_dx = _as_finite_float(grid_data.get("dx"), "grid.dx")
    grid_dy = _as_finite_float(grid_data.get("dy"), "grid.dy")

    if sheet_width <= 0.0 or sheet_height <= 0.0:
        raise ValueError("Ширина и высота листа должны быть положительными.")
    if grid_dx <= 0.0 or grid_dy <= 0.0:
        raise ValueError("Шаги сетки должны быть положительными.")

    polygons: list[PolygonInput] = []
    for polygon_index, polygon_data_item in enumerate(polygon_data):
        if not isinstance(polygon_data_item, dict):
            raise ValueError(
                f"Элемент polygons[{polygon_index}] должен быть объектом."
            )

        vertices_data = polygon_data_item.get("vertices")
        if not isinstance(vertices_data, list):
            raise ValueError(
                f"У многоугольника {polygon_index + 1} отсутствует массив vertices."
            )
        if len(vertices_data) < 3:
            raise ValueError(
                f"У многоугольника {polygon_index + 1} должно быть не менее трёх вершин."
            )

        vertices: list[Point2D] = []
        for vertex_index, vertex in enumerate(vertices_data):
            if not isinstance(vertex, (list, tuple)) or len(vertex) != 2:
                raise ValueError(
                    f"Вершина {vertex_index + 1} многоугольника "
                    f"{polygon_index + 1} должна содержать x и y."
                )
            x = _as_finite_float(
                vertex[0], f"polygons[{polygon_index}].vertices[{vertex_index}].x"
            )
            y = _as_finite_float(
                vertex[1], f"polygons[{polygon_index}].vertices[{vertex_index}].y"
            )
            vertices.append((x, y))

        name_data = polygon_data_item.get("name", f"Деталь {polygon_index + 1}")
        if not isinstance(name_data, str) or not name_data.strip():
            name_data = f"Деталь {polygon_index + 1}"

        polygons.append(PolygonInput(name_data, tuple(vertices)))

    return PackingProblem(
        sheet_width=sheet_width,
        sheet_height=sheet_height,
        grid_dx=grid_dx,
        grid_dy=grid_dy,
        polygons=tuple(polygons),
    )


def load_problem(path: str | os.PathLike[str]) -> PackingProblem:
    """Load problem geometry from a UTF-8 JSON file."""
    json_path = Path(path).expanduser()
    try:
        with json_path.open("r", encoding="utf-8") as input_file:
            data = json.load(input_file)
    except FileNotFoundError as exc:
        raise FileNotFoundError(f"Файл с исходными данными не найден: {json_path}") from exc
    except json.JSONDecodeError as exc:
        raise ValueError(
            f"Некорректный JSON в строке {exc.lineno}, столбце {exc.colno}: {exc.msg}"
        ) from exc

    return problem_from_dict(data)


def _candidate_library_paths() -> list[Path]:
    """Return likely build outputs for Linux, macOS and Windows."""
    module_dir = Path(__file__).resolve().parent
    project_roots = [module_dir, module_dir.parent]

    if sys.platform == "win32":
        library_names = ("packing.dll", "libpacking.dll")
    elif sys.platform == "darwin":
        library_names = ("libpacking.dylib", "packing.dylib")
    else:
        library_names = ("libpacking.so",)

    candidates: list[Path] = []
    for root in project_roots:
        for build_dir in (root / "build", root / "cmake-build-debug", root / "cmake-build-release"):
            for library_name in library_names:
                candidates.append(build_dir / library_name)
                candidates.append(build_dir / "Debug" / library_name)
                candidates.append(build_dir / "Release" / library_name)

    # Удаляем дубликаты, сохраняя порядок поиска.
    return list(dict.fromkeys(candidates))


class PackingAPI:
    """Loads the compiled C library and runs its packing algorithms."""

    def __init__(self, library_path: str | os.PathLike[str] | None = None) -> None:
        env_library_path = os.environ.get("PACKING_LIBRARY")
        requested_path = library_path or env_library_path

        if requested_path is not None:
            resolved_path = Path(requested_path).expanduser().resolve()
            if not resolved_path.is_file():
                raise FileNotFoundError(
                    f"Динамическая библиотека не найдена: {resolved_path}"
                )
        else:
            resolved_path = next(
                (candidate.resolve() for candidate in _candidate_library_paths()
                 if candidate.is_file()),
                None,
            )
            if resolved_path is None:
                searched_paths = "\n".join(
                    f"  - {path}" for path in _candidate_library_paths()
                )
                raise FileNotFoundError(
                    "Не найдена динамическая библиотека libpacking.\n"
                    "Сначала соберите проект командой:\n"
                    "  cmake -S . -B build\n"
                    "  cmake --build build --parallel\n"
                    "Проверенные расположения:\n"
                    f"{searched_paths}\n"
                    "Либо задайте переменную окружения PACKING_LIBRARY."
                )

        try:
            self._library = ctypes.CDLL(str(resolved_path))
        except OSError as exc:
            raise OSError(
                f"Не удалось загрузить библиотеку {resolved_path}: {exc}"
            ) from exc

        run_function = self._library.packing_api_run
        size_t_pointer = ctypes.POINTER(ctypes.c_size_t)
        double_pointer = ctypes.POINTER(ctypes.c_double)
        byte_pointer = ctypes.POINTER(ctypes.c_ubyte)

        run_function.argtypes = [
            ctypes.c_int,
            ctypes.c_double,
            ctypes.c_double,
            ctypes.c_double,
            ctypes.c_double,
            ctypes.c_size_t,
            size_t_pointer,
            double_pointer,
            ctypes.c_size_t,
            byte_pointer,
            double_pointer,
            double_pointer,
            size_t_pointer,
            double_pointer,
            double_pointer,
        ]
        run_function.restype = ctypes.c_short
        self._functions = _CtypesFunctions(run=run_function)
        self.library_path = resolved_path

    def run(self, problem: PackingProblem, algorithm: Algorithm) -> PackingResult:
        """Run one algorithm and return placements in original polygon order."""
        if not isinstance(problem, PackingProblem):
            raise TypeError("Аргумент problem должен иметь тип PackingProblem.")
        if algorithm == "bottom_left":
            algorithm_id = PACKING_ALGORITHM_BOTTOM_LEFT
        elif algorithm == "backtracking":
            algorithm_id = PACKING_ALGORITHM_BACKTRACKING
        else:
            raise ValueError(
                "Неизвестный алгоритм. Допустимы 'bottom_left' и 'backtracking'."
            )

        polygon_count = len(problem.polygons)
        total_vertex_count = sum(len(polygon.vertices) for polygon in problem.polygons)

        size_t_array_type = ctypes.c_size_t * polygon_count
        double_array_type = ctypes.c_double * (2 * total_vertex_count)
        byte_array_type = ctypes.c_ubyte * polygon_count
        output_double_array_type = ctypes.c_double * polygon_count

        if polygon_count:
            vertex_counts_array = size_t_array_type(
                *(len(polygon.vertices) for polygon in problem.polygons)
            )
            placed_array = byte_array_type()
            placement_x_array = output_double_array_type()
            placement_y_array = output_double_array_type()
        else:
            vertex_counts_array = None
            placed_array = None
            placement_x_array = None
            placement_y_array = None

        if total_vertex_count:
            flattened_coordinates = [
                coordinate
                for polygon in problem.polygons
                for point in polygon.vertices
                for coordinate in point
            ]
            vertices_array = double_array_type(*flattened_coordinates)
        else:
            vertices_array = None

        placed_count_value = ctypes.c_size_t(0)
        placed_area_value = ctypes.c_double(0.0)
        utilization_value = ctypes.c_double(0.0)

        with _API_CALL_LOCK:
            status = self._functions.run(
                algorithm_id,
                problem.sheet_width,
                problem.sheet_height,
                problem.grid_dx,
                problem.grid_dy,
                polygon_count,
                vertex_counts_array,
                vertices_array,
                polygon_count,
                placed_array,
                placement_x_array,
                placement_y_array,
                ctypes.byref(placed_count_value),
                ctypes.byref(placed_area_value),
                ctypes.byref(utilization_value),
            )

        if status != PACKING_OK:
            raise PackingAPIError(status)

        placements: list[Placement | None] = []
        for polygon_index in range(polygon_count):
            if placed_array[polygon_index]:
                placements.append(
                    Placement(
                        x=float(placement_x_array[polygon_index]),
                        y=float(placement_y_array[polygon_index]),
                    )
                )
            else:
                placements.append(None)

        return PackingResult(
            algorithm=algorithm,
            placements=tuple(placements),
            placed_count=int(placed_count_value.value),
            placed_area=float(placed_area_value.value),
            utilization=float(utilization_value.value),
        )

    def run_both(self, problem: PackingProblem) -> dict[str, PackingResult]:
        """Run Bottom-Left and Backtracking sequentially on independent C copies."""
        return {
            "bottom_left": self.run(problem, "bottom_left"),
            "backtracking": self.run(problem, "backtracking"),
        }


__all__ = [
    "Algorithm",
    "PackingAPI",
    "PackingAPIError",
    "PackingProblem",
    "PackingResult",
    "Placement",
    "PolygonInput",
    "load_problem",
    "problem_from_dict",
]
