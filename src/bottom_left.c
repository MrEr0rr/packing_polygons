#include "packing.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>


PackingResult run_bottom_left_algorithm(const Sheet         *sheet,
                                    PolygonSet          *polygon_set,
                                    const PlacementGrid *grid) 
{
    PackingResult result            = {0};

    size_t        *order            = NULL;
    size_t        polygon_index     = 0;
    size_t        order_position    = 0;
    size_t        x_step            = 0;
    size_t        y_step            = 0;

    double        candidate_x       = 0.0;
    double        candidate_y       = 0.0;
    double        previous_x        = 0.0;
    double        previous_y        = 0.0;

    bool          has_previous_x    = false;
    bool          has_previous_y    = false;
    bool          polygon_placed    = false;
    bool          x_search_active   = false;
    bool          y_search_active   = false;

    long double   total_placed_area = 0.0L;

    packing_status = PACKING_OK;

    if (validate_input_data(sheet, polygon_set, grid)) {
        polygon_index = 0;

        while (polygon_index < polygon_set->count &&
               packing_status == PACKING_OK) {
            normalize_polygon(&polygon_set->polygons[polygon_index]);
            polygon_index++;
        }

        if (packing_status == PACKING_OK) {
            calculate_all_polygons_areas(polygon_set);
        }

        if (packing_status == PACKING_OK) {
            order = sort_polygons_by_area(polygon_set);
        }

        if (packing_status == PACKING_OK) {
            if (polygon_set->count > SIZE_MAX / sizeof(*result.placements)) {
                packing_status = PACKING_ERR_NO_MEM;
            } else if (polygon_set->count > 0) {
                result.placements = calloc(polygon_set->count, sizeof(*result.placements));

                if (result.placements == NULL) {
                    packing_status = PACKING_ERR_NO_MEM;
                } else {
                    result.count = polygon_set->count;
                }
            }
        }

        order_position = 0;

        while (order_position < polygon_set->count &&
               packing_status == PACKING_OK) {
            polygon_index   = order[order_position];
            polygon_placed  = false;
            y_step          = 0;
            has_previous_y  = false;
            y_search_active = true;

            while (y_search_active && !polygon_placed &&
                   packing_status == PACKING_OK) {
                candidate_y = (double)y_step * grid->dy;

                if (!isfinite(candidate_y) || candidate_y > sheet->height) {
                    y_search_active = false;
                } else if (has_previous_y && candidate_y <= previous_y) {
                    packing_status  = PACKING_ERR_INVALID_GEOMETRY;
                    y_search_active = false;
                } else {
                    x_step          = 0;
                    has_previous_x  = false;
                    x_search_active = true;

                    while (x_search_active && !polygon_placed &&
                           packing_status == PACKING_OK) {
                        candidate_x = (double)x_step * grid->dx;

                        if (!isfinite(candidate_x) || candidate_x > sheet->width) {
                            x_search_active = false;
                        } else if (has_previous_x && candidate_x <= previous_x) {
                            packing_status  = PACKING_ERR_INVALID_GEOMETRY;
                            x_search_active = false; 
                        } else {
                            if (can_place_polygon(&polygon_set->polygons[polygon_index],
                                                  candidate_x, candidate_y,
                                                  sheet, polygon_set,
                                                  result.placements, result.count)) {
                                place_polygon(result.placements,
                                              polygon_index,
                                              polygon_index,
                                              candidate_x,
                                              candidate_y);
                                if (packing_status == PACKING_OK) {
                                    polygon_placed = true;
                                    result.placed_count++;
                                    total_placed_area += (long double)polygon_set->polygons[polygon_index].area;
                                    if (!isfinite(total_placed_area) ||
                                        total_placed_area > (long double)DBL_MAX) {
                                        packing_status = PACKING_ERR_INVALID_GEOMETRY;
                                    } else {
                                        result.placed_area = (double)total_placed_area;
                                    }
                                }
                            }

                            if (!polygon_placed && packing_status == PACKING_OK) {
                                previous_x     = candidate_x;
                                has_previous_x = true;

                                if (x_step == SIZE_MAX) {
                                    packing_status  = PACKING_ERR_INVALID_GEOMETRY;
                                    x_search_active = false;
                                } else {
                                    x_step++;
                                }
                            }
                        }
                    }

                    if (!polygon_placed && packing_status == PACKING_OK) {
                        previous_y     = candidate_y;
                        has_previous_y = true;

                        if (y_step == SIZE_MAX) {
                            packing_status  = PACKING_ERR_INVALID_GEOMETRY;
                            y_search_active = false;
                        } else {
                            y_step++;
                        }
                    }
                }
            }
    
            order_position++;
        }

        if (packing_status == PACKING_OK) {
            result.utilization = calculate_utilization(sheet, result.placed_area);
        }
    }

    free(order);

    if (packing_status != PACKING_OK) {
        free(result.placements);
        result.placements   = NULL;
        result.count        = 0;
        result.placed_count = 0;
        result.placed_area  = 0.0;
        result.utilization  = 0.0;
    }

    return result;
}
