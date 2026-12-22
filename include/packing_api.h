#ifndef PACKING_API_H
#define PACKING_API_H

#include "packing.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Идентификаторы алгоритмов для packing_api_run(). */
enum {
    PACKING_ALGORITHM_BOTTOM_LEFT = 0,
    PACKING_ALGORITHM_BACKTRACKING = 1
};

/*
 * Запускает выбранный алгоритм упаковки.
 *
 * Входная геометрия:
 *   vertex_counts[i] — число вершин многоугольника i;
 *   vertices_xy      — общий плоский массив координат вида x0, y0, x1, y1, ...;
 *                      сначала записаны все вершины P0, затем P1 и т.д.
 *
 * Выходные массивы индексируются исходным номером многоугольника:
 *   placed[i]       — 1, если многоугольник размещён, иначе 0;
 *   placement_x[i]  — смещение по X для исходных координат пользователя;
 *   placement_y[i]  — смещение по Y для исходных координат пользователя.
 *
 * output_capacity должен быть не меньше polygon_count.
 * Указатели placed_count, placed_area и utilization обязательны.
 * При polygon_count > 0 обязательны также placed, placement_x и placement_y.
 *
 * Возвращает код PACKING_* из packing.h.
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
    double *utilization
);

#ifdef __cplusplus
}
#endif

#endif
