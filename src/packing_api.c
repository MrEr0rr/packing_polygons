#include "packing_api.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

/*
 * Адаптер для вызова библиотеки из Python через ctypes.
 * Геометрия копируется во внутренние структуры библиотеки, поэтому
 * алгоритмы могут нормализовать многоугольники, не изменяя входные массивы.
 */
PackingStatus packing_api_run(
    int algorithm,
    double sheet_width,
    double sheet_height,
    double grid_dx,
    double grid_dy,
    size_t polygon_count,
    const size_t *vertex_counts,
    const double *vertices_xy,
    size_t output_capacity,
    unsigned char *placed,
    double *placement_x,
    double *placement_y,
    size_t *placed_count,
    double *placed_area,
    double *utilization)
{
    Sheet sheet = {sheet_width, sheet_height};
    PlacementGrid grid = {grid_dx, grid_dy};
    PolygonSet polygon_set = {NULL, polygon_count};
    Polygon *polygons = NULL;
    Point *vertices = NULL;
    Point *original_minimums = NULL;
    PackingResult result = {0};

    size_t total_vertex_count = 0;
    size_t vertex_offset = 0;
    size_t polygon_index = 0;
    size_t vertex_index = 0;
    size_t output_index = 0;
    double minimum_x = 0.0;
    double minimum_y = 0.0;
    bool has_finite_vertex = false;

    /* Каждый внешний вызов API начинает независимую операцию. */
    packing_status = PACKING_OK;

    if (placed_count != NULL) {
        *placed_count = 0;
    }
    if (placed_area != NULL) {
        *placed_area = 0.0;
    }
    if (utilization != NULL) {
        *utilization = 0.0;
    }

    if (algorithm != PACKING_ALGORITHM_BOTTOM_LEFT &&
        algorithm != PACKING_ALGORITHM_BACKTRACKING) {
        packing_status = PACKING_ERR_INVALID_ARG;
    } else if (placed_count == NULL || placed_area == NULL ||
               utilization == NULL ||
               (polygon_count > 0 &&
                (vertex_counts == NULL || placed == NULL ||
                 placement_x == NULL || placement_y == NULL ||
                 output_capacity < polygon_count))) {
        packing_status = PACKING_ERR_INVALID_ARG;
    }

    if (packing_status == PACKING_OK && polygon_count > 0) {
        output_index = 0;
        while (output_index < polygon_count) {
            placed[output_index] = 0U;
            placement_x[output_index] = 0.0;
            placement_y[output_index] = 0.0;
            output_index++;
        }
    }

    if (packing_status == PACKING_OK && polygon_count > 0) {
        if (polygon_count > SIZE_MAX / sizeof(*polygons) ||
            polygon_count > SIZE_MAX / sizeof(*original_minimums)) {
            packing_status = PACKING_ERR_NO_MEM;
        } else {
            polygon_index = 0;
            while (polygon_index < polygon_count &&
                   packing_status == PACKING_OK) {
                if (vertex_counts[polygon_index] >
                    SIZE_MAX - total_vertex_count) {
                    packing_status = PACKING_ERR_NO_MEM;
                } else {
                    total_vertex_count += vertex_counts[polygon_index];
                }
                polygon_index++;
            }
        }
    }

    if (packing_status == PACKING_OK && total_vertex_count > 0 &&
        vertices_xy == NULL) {
        packing_status = PACKING_ERR_INVALID_ARG;
    }

    if (packing_status == PACKING_OK &&
        (total_vertex_count > SIZE_MAX / 2 ||
         total_vertex_count > SIZE_MAX / sizeof(*vertices))) {
        packing_status = PACKING_ERR_NO_MEM;
    }

    if (packing_status == PACKING_OK && polygon_count > 0) {
        polygons = calloc(polygon_count, sizeof(*polygons));
        original_minimums = calloc(polygon_count,
                                  sizeof(*original_minimums));
        /* Один элемент нужен и для безопасной обработки нулевой суммы вершин. */
        vertices = malloc((total_vertex_count > 0 ? total_vertex_count : 1) *
                          sizeof(*vertices));

        if (polygons == NULL || original_minimums == NULL ||
            vertices == NULL) {
            packing_status = PACKING_ERR_NO_MEM;
        }
    }

    if (packing_status == PACKING_OK && polygon_count > 0) {
        polygon_set.polygons = polygons;
        vertex_offset = 0;
        polygon_index = 0;

        while (polygon_index < polygon_count &&
               packing_status == PACKING_OK) {
            polygons[polygon_index].vertices = vertices + vertex_offset;
            polygons[polygon_index].vertex_count =
                vertex_counts[polygon_index];

            minimum_x = DBL_MAX;
            minimum_y = DBL_MAX;
            has_finite_vertex = false;
            vertex_index = 0;

            while (vertex_index < vertex_counts[polygon_index]) {
                double coordinate_x = vertices_xy[2 * vertex_offset];
                double coordinate_y = vertices_xy[2 * vertex_offset + 1];

                vertices[vertex_offset].x = coordinate_x;
                vertices[vertex_offset].y = coordinate_y;

                if (isfinite(coordinate_x) && isfinite(coordinate_y)) {
                    if (!has_finite_vertex || coordinate_x < minimum_x) {
                        minimum_x = coordinate_x;
                    }
                    if (!has_finite_vertex || coordinate_y < minimum_y) {
                        minimum_y = coordinate_y;
                    }
                    has_finite_vertex = true;
                }

                vertex_offset++;
                vertex_index++;
            }

            if (has_finite_vertex) {
                original_minimums[polygon_index].x = minimum_x;
                original_minimums[polygon_index].y = minimum_y;
            }

            polygon_index++;
        }
    }

    if (packing_status == PACKING_OK) {
        if (algorithm == PACKING_ALGORITHM_BOTTOM_LEFT) {
            result = run_bottom_left_algorithm(&sheet, &polygon_set, &grid);
        } else {
            result = run_backtracking(&sheet, &polygon_set, &grid);
        }
    }

    if (packing_status == PACKING_OK) {
        if (result.count != polygon_count ||
            (polygon_count > 0 && result.placements == NULL)) {
            packing_status = PACKING_ERR_INVALID_GEOMETRY;
        }
    }

    if (packing_status == PACKING_OK) {
        output_index = 0;
        while (output_index < polygon_count) {
            if (result.placements[output_index].placed) {
                placed[output_index] = 1U;
                /*
                 * Переводим смещение из нормализованной системы координат
                 * в исходную: Python сможет рисовать исходные вершины напрямую.
                 */
                placement_x[output_index] =
                    result.placements[output_index].x -
                    original_minimums[output_index].x;
                placement_y[output_index] =
                    result.placements[output_index].y -
                    original_minimums[output_index].y;
            } else {
                placed[output_index] = 0U;
                placement_x[output_index] = 0.0;
                placement_y[output_index] = 0.0;
            }
            output_index++;
        }

        *placed_count = result.placed_count;
        *placed_area = result.placed_area;
        *utilization = result.utilization;
    }

    free(result.placements);
    free(polygons);
    free(vertices);
    free(original_minimums);

    return packing_status;
}
