#include "packing.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

PackingStatus packing_status = PACKING_OK;


/* Проверяет входные данные и вычисляет ограничивающие прямоугольники. */
bool validate_input_data(const Sheet         *sheet,
                         const PolygonSet    *polygon_set,
                         const PlacementGrid *grid) {
    bool is_valid = false;
    size_t polygon_index = 0;
    size_t vertex_index = 0;

    if (packing_status == PACKING_OK) {
        if (sheet == NULL || polygon_set == NULL || grid == NULL) {
            packing_status = PACKING_ERR_INVALID_ARG;
        } else if (!isfinite(sheet->width) || !isfinite(sheet->height) ||
                   !isfinite(grid->dx) || !isfinite(grid->dy) ||
                   sheet->width <= 0.0 || sheet->height <= 0.0 ||
                   grid->dx <= 0.0 || grid->dy <= 0.0) {
            packing_status = PACKING_ERR_INVALID_GEOMETRY;
        } else if (polygon_set->count > 0 && polygon_set->polygons == NULL) {
            packing_status = PACKING_ERR_INVALID_ARG;
        } else {
            while (polygon_index < polygon_set->count &&
                   packing_status == PACKING_OK) {
                Polygon *polygon = &polygon_set->polygons[polygon_index];

                if (polygon->vertices == NULL) {
                    packing_status = PACKING_ERR_INVALID_ARG;
                } else if (polygon->vertex_count < 3) {
                    packing_status = PACKING_ERR_DEGENERATE_POLYGON;
                } else {
                    vertex_index = 0;

                    while (vertex_index < polygon->vertex_count &&
                           packing_status == PACKING_OK) {
                        if (!isfinite(polygon->vertices[vertex_index].x) ||
                            !isfinite(polygon->vertices[vertex_index].y)) {
                            packing_status = PACKING_ERR_INVALID_GEOMETRY;
                        }

                        vertex_index++;
                    }

                    if (packing_status == PACKING_OK) {
                        calculate_bounding_box(polygon);
                    }
                }

                polygon_index++;
            }

            if (packing_status == PACKING_OK) {
                is_valid = true;
            }
        }
    }

    return is_valid;
}


/* Вычисляет площадь каждого многоугольника. */
void calculate_all_polygons_areas(PolygonSet *polygon_set) {
    size_t polygon_index = 0;

    if (packing_status == PACKING_OK) {
        if (polygon_set == NULL ||
            (polygon_set->count > 0 && polygon_set->polygons == NULL)) {
            packing_status = PACKING_ERR_INVALID_ARG;
        } else {
            while (polygon_index < polygon_set->count &&
                   packing_status == PACKING_OK) {
                double area = calculate_polygon_area(
                    &polygon_set->polygons[polygon_index]);

                if (packing_status == PACKING_OK) {
                    if (!isfinite(area)) {
                        packing_status = PACKING_ERR_INVALID_GEOMETRY;
                    } else if (area <= 0.0) {
                        packing_status = PACKING_ERR_DEGENERATE_POLYGON;
                    } else {
                        polygon_set->polygons[polygon_index].area = area;
                    }
                }

                polygon_index++;
            }
        }
    }
}


/* Возвращает индексы многоугольников по убыванию площади.
   Исходный массив polygon_set->polygons не переставляется. */
size_t *sort_polygons_by_area(const PolygonSet *polygon_set) {
    size_t *order = NULL;
    size_t order_position = 0;

    if (packing_status == PACKING_OK) {
        if (polygon_set == NULL ||
            (polygon_set->count > 0 && polygon_set->polygons == NULL)) {
            packing_status = PACKING_ERR_INVALID_ARG;
        } else if (polygon_set->count > 0) {
            if (polygon_set->count > SIZE_MAX / sizeof(*order)) {
                packing_status = PACKING_ERR_NO_MEM;
            } else {
                order = malloc(polygon_set->count * sizeof(*order));

                if (order == NULL) {
                    packing_status = PACKING_ERR_NO_MEM;
                } else {
                    order_position = 0;

                    while (order_position < polygon_set->count &&
                           packing_status == PACKING_OK) {
                        double area = polygon_set->polygons[order_position].area;

                        if (!isfinite(area)) {
                            packing_status = PACKING_ERR_INVALID_GEOMETRY;
                        } else if (area <= 0.0) {
                            packing_status = PACKING_ERR_DEGENERATE_POLYGON;
                        } else {
                            order[order_position] = order_position;
                        }

                        order_position++;
                    }

                    order_position = 1;

                    while (order_position < polygon_set->count &&
                           packing_status == PACKING_OK) {
                        size_t current_polygon_index = order[order_position];
                        size_t insertion_position = order_position;

                        while (insertion_position > 0 &&
                               packing_status == PACKING_OK &&
                               polygon_set->polygons[
                                   order[insertion_position - 1]].area <
                               polygon_set->polygons[current_polygon_index].area) {
                            order[insertion_position] =
                                order[insertion_position - 1];
                            insertion_position--;
                        }

                        order[insertion_position] = current_polygon_index;
                        order_position++;
                    }
                }
            }
        }
    }

    if (packing_status != PACKING_OK) {
        free(order);
        order = NULL;
    }

    return order;
}


/* Проверяет, можно ли разместить многоугольник в заданной точке. */
bool can_place_polygon(const Polygon    *polygon,
                       double           x,
                       double           y,
                       const Sheet      *sheet,
                       const PolygonSet *polygon_set,
                       const Placement  *placements,
                       size_t           placement_count) {
    bool can_place = false;
    bool polygon_found = false;
    size_t polygon_index = 0;
    size_t placement_position = 0;

    if (packing_status == PACKING_OK) {
        if (polygon == NULL || sheet == NULL || polygon_set == NULL ||
            polygon_set->polygons == NULL ||
            (placement_count > 0 && placements == NULL)) {
            packing_status = PACKING_ERR_INVALID_ARG;
        } else if (!isfinite(x) || !isfinite(y)) {
            packing_status = PACKING_ERR_INVALID_GEOMETRY;
        } else {
            /* Находим индекс переданного многоугольника в PolygonSet. */
            while (polygon_index < polygon_set->count &&
                   !polygon_found && packing_status == PACKING_OK) {
                if (&polygon_set->polygons[polygon_index] == polygon) {
                    polygon_found = true;
                } else {
                    polygon_index++;
                }
            }

            if (!polygon_found) {
                packing_status = PACKING_ERR_INVALID_ARG;
            } else if (polygon->vertices == NULL || polygon->vertex_count < 3) {
                packing_status = PACKING_ERR_INVALID_GEOMETRY;
            } else if (is_polygon_inside_sheet(polygon, x, y, sheet)) {
                can_place = true;

                while (placement_position < placement_count &&
                       can_place && packing_status == PACKING_OK) {
                    const Placement *placement =
                        &placements[placement_position];

                    if (placement->placed &&
                        placement->polygon_index != polygon_index) {
                        size_t other_polygon_index = placement->polygon_index;

                        if (other_polygon_index >= polygon_set->count) {
                            packing_status = PACKING_ERR_INVALID_ARG;
                            can_place = false;
                        } else if (!isfinite(placement->x) ||
                                   !isfinite(placement->y)) {
                            packing_status = PACKING_ERR_INVALID_GEOMETRY;
                            can_place = false;
                        } else if (bounding_boxes_intersect(
                                       polygon, x, y,
                                       &polygon_set->polygons[other_polygon_index],
                                       placement->x, placement->y)) {
                            if (polygons_intersect(
                                    polygon, x, y,
                                    &polygon_set->polygons[other_polygon_index],
                                    placement->x, placement->y)) {
                                can_place = false;
                            }
                        }
                    }

                    placement_position++;
                }
            }
        }
    }

    if (packing_status != PACKING_OK) {
        can_place = false;
    }

    return can_place;
}


/* Записывает размещение в заданную ячейку массива placements. */
void place_polygon(Placement *placements,
                   size_t placement_index,
                   size_t polygon_index,
                   double x,
                   double y) {
    if (packing_status == PACKING_OK) {
        if (placements == NULL) {
            packing_status = PACKING_ERR_INVALID_ARG;
        } else if (!isfinite(x) || !isfinite(y)) {
            packing_status = PACKING_ERR_INVALID_GEOMETRY;
        } else {
            placements[placement_index].polygon_index = polygon_index;
            placements[placement_index].x = x;
            placements[placement_index].y = y;
            placements[placement_index].placed = true;
        }
    }
}


/* Отменяет размещение в заданной ячейке массива placements. */
void remove_polygon(Placement *placements, size_t placement_index) {
    if (packing_status == PACKING_OK) {
        if (placements == NULL) {
            packing_status = PACKING_ERR_INVALID_ARG;
        } else {
            placements[placement_index].placed = false;
        }
    }
}


/* Вычисляет процент площади листа, занятой размещёнными деталями. */
double calculate_utilization(const Sheet *sheet, double placed_area) {
    double utilization = 0.0;

    if (packing_status == PACKING_OK) {
        if (sheet == NULL) {
            packing_status = PACKING_ERR_INVALID_ARG;
        } else if (!isfinite(sheet->width) || !isfinite(sheet->height) ||
                   !isfinite(placed_area) || sheet->width <= 0.0 ||
                   sheet->height <= 0.0 || placed_area < 0.0) {
            packing_status = PACKING_ERR_INVALID_GEOMETRY;
        } else {
            long double sheet_area = (long double)sheet->width *
                                     (long double)sheet->height;
            long double value = ((long double)placed_area / sheet_area) *
                                100.0L;

            if (!isfinite(sheet_area) || !isfinite(value) ||
                sheet_area <= 0.0L || value > (long double)DBL_MAX ||
                value < 0.0L) {
                packing_status = PACKING_ERR_INVALID_GEOMETRY;
            } else {
                utilization = (double)value;
            }
        }
    }

    return utilization;
}
