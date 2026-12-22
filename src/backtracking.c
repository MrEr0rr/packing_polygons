#include "packing.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>


bool is_better_solution(double current_area,
                        size_t current_count,
                        double best_area,
                        size_t best_count)
{
    bool is_better = false;

    if (packing_status == PACKING_OK) {
        if (!isfinite(current_area) || !isfinite(best_area) ||
            current_area < 0.0 || best_area < 0.0) {
            packing_status = PACKING_ERR_INVALID_GEOMETRY;
        } else if (current_area > best_area) {
            is_better = true;
        } else if (current_area == best_area &&
                   current_count > best_count) {
            is_better = true;
        }
    }

    return is_better;
}


void save_best_solution(BacktrackingContext *context)
{
    size_t polygon_index = 0;

    if (packing_status == PACKING_OK) {
        if (context == NULL || context->polygon_set == NULL) {
            packing_status = PACKING_ERR_INVALID_ARG;
        } else if (context->polygon_set->count > 0 &&
                   (context->current_placements == NULL ||
                    context->best_placements == NULL)) {
            packing_status = PACKING_ERR_INVALID_ARG;
        } else if (!isfinite(context->current_area) ||
                   context->current_area < 0.0 ||
                   context->current_count > context->polygon_set->count) {
            packing_status = PACKING_ERR_INVALID_GEOMETRY;
        } else {
            while (polygon_index < context->polygon_set->count &&
                   packing_status == PACKING_OK) {
                context->best_placements[polygon_index] = context->current_placements[polygon_index];
                polygon_index++;
            }

            if (packing_status == PACKING_OK) {
                context->best_area  = context->current_area;
                context->best_count = context->current_count;
                context->best_found = true;
            }
        }
    }
}


void backtracking_search(size_t order_position,
                         BacktrackingContext *context)
{
    size_t      polygon_count       = 0;
    size_t      polygon_index       = 0;
    size_t      next_order_position = 0;
    size_t      x_step              = 0;
    size_t      y_step              = 0;

    double      candidate_x         = 0.0;
    double      candidate_y         = 0.0;
    double      previous_x          = 0.0;
    double      previous_y          = 0.0;
    double      maximum_x_position  = 0.0;
    double      maximum_y_position  = 0.0;
    double      previous_area       = 0.0;

    size_t      previous_count      = 0;

    Placement   previous_placement  = {0};

    long double updated_area        = 0.0L;

    bool        has_previous_x      = false;
    bool        has_previous_y      = false;
    bool        x_search_active     = false;
    bool        y_search_active     = false;

    if (packing_status == PACKING_OK) {
        if (context == NULL || context->sheet == NULL ||
            context->polygon_set == NULL || context->grid == NULL) {
            packing_status = PACKING_ERR_INVALID_ARG;
        } else {
            polygon_count = context->polygon_set->count;

            if ((polygon_count > 0 && context->polygon_set->polygons == NULL) ||
                (polygon_count > 0 && context->order == NULL) ||
                (polygon_count > 0 && context->current_placements == NULL) ||
                (polygon_count > 0 && context->best_placements == NULL)) {
                packing_status = PACKING_ERR_INVALID_ARG;
            } else if (!isfinite(context->sheet->width) ||
                       !isfinite(context->sheet->height) ||
                       !isfinite(context->grid->dx) ||
                       !isfinite(context->grid->dy) ||
                       context->sheet->width <= 0.0 ||
                       context->sheet->height <= 0.0 ||
                       context->grid->dx <= 0.0 ||
                       context->grid->dy <= 0.0) {
                packing_status = PACKING_ERR_INVALID_GEOMETRY;
            } else if (!isfinite(context->current_area) ||
                       context->current_area < 0.0 ||
                       context->current_count > polygon_count) {
                packing_status = PACKING_ERR_INVALID_GEOMETRY;
            } else if (order_position >= polygon_count) {
                if (!context->best_found ||
                    is_better_solution(context->current_area,
                                       context->current_count,
                                       context->best_area,
                                       context->best_count)) {
                    save_best_solution(context);
                }
            } else {
                polygon_index = context->order[order_position];

                if (polygon_index >= polygon_count) {
                    packing_status = PACKING_ERR_INVALID_ARG;
                } else {
                    const Polygon *polygon = &context->polygon_set->polygons[polygon_index];

                    if (!isfinite(polygon->area) || polygon->area <= 0.0 ||
                        !isfinite(polygon->max_x) ||
                        !isfinite(polygon->max_y) ||
                        polygon->max_x < 0.0 || polygon->max_y < 0.0) {
                        packing_status = PACKING_ERR_INVALID_GEOMETRY;
                    } else {
                        maximum_x_position  = context->sheet->width - polygon->max_x;
                        maximum_y_position  = context->sheet->height - polygon->max_y;

                        next_order_position = order_position + 1;
                        y_step              = 0;
                        has_previous_y      = false;
                        y_search_active     = true;

                        while (y_search_active &&
                               packing_status == PACKING_OK) {
                            candidate_y = (double)y_step * context->grid->dy;

                            if (!isfinite(candidate_y) ||
                                candidate_y > maximum_y_position) {
                                y_search_active = false;
                            } else if (has_previous_y &&
                                       candidate_y <= previous_y) {
                                packing_status  = PACKING_ERR_INVALID_GEOMETRY;
                                y_search_active = false;
                            } else {
                                previous_y      = candidate_y;
                                has_previous_y  = true;

                                x_step          = 0;
                                has_previous_x  = false;
                                x_search_active = true;

                                while (x_search_active && packing_status == PACKING_OK) {
                                    candidate_x = (double)x_step * context->grid->dx;

                                    if (!isfinite(candidate_x) ||
                                        candidate_x > maximum_x_position) {
                                        x_search_active = false;
                                    } else if (has_previous_x &&
                                               candidate_x <= previous_x) {
                                        packing_status  = PACKING_ERR_INVALID_GEOMETRY;
                                        x_search_active = false;
                                    } else {
                                        previous_x     = candidate_x;
                                        has_previous_x = true;

                                        if (can_place_polygon(
                                                polygon,
                                                candidate_x,
                                                candidate_y,
                                                context->sheet,
                                                context->polygon_set,
                                                context->current_placements,
                                                polygon_count)) {
                                            previous_placement = context->current_placements[polygon_index];
                                            previous_area      = context->current_area;
                                            previous_count     = context->current_count;

                                            updated_area = (long double)previous_area + (long double)polygon->area;

                                            if (!isfinite(updated_area) ||
                                                updated_area > (long double)DBL_MAX ||
                                                previous_count == SIZE_MAX) {
                                                packing_status = PACKING_ERR_INVALID_GEOMETRY;
                                            } else {
                                                place_polygon(
                                                    context->current_placements,
                                                    polygon_index,
                                                    polygon_index,
                                                    candidate_x,
                                                    candidate_y);

                                                if (packing_status == PACKING_OK) {
                                                    context->current_area  = (double)updated_area;
                                                    context->current_count = previous_count + 1;

                                                    backtracking_search(next_order_position, context);
                                                }

                                                context->current_placements[polygon_index] = previous_placement;
                                                context->current_area  = previous_area;
                                                context->current_count = previous_count;
                                            }
                                        }

                                        if (packing_status == PACKING_OK) {
                                            if (x_step == SIZE_MAX) {
                                                packing_status  = PACKING_ERR_INVALID_GEOMETRY;
                                                x_search_active = false;
                                            } else {
                                                x_step++;
                                            }
                                        }
                                    }
                                }

                                if (packing_status == PACKING_OK) {
                                    if (y_step == SIZE_MAX) {
                                        packing_status  = PACKING_ERR_INVALID_GEOMETRY;
                                        y_search_active = false;
                                    } else {
                                        y_step++;
                                    }
                                }
                            }
                        }

                        if (packing_status == PACKING_OK) {
                            backtracking_search(next_order_position, context);
                        }
                    }
                }
            }
        }
    }
}


PackingResult run_backtracking(const Sheet         *sheet,
                               PolygonSet          *polygon_set,
                               const PlacementGrid *grid)
{
    PackingResult       result        = {0};
    BacktrackingContext context       = {0};

    size_t              polygon_index = 0;
    size_t              polygon_count = 0;

    packing_status = PACKING_OK;

    if (validate_input_data(sheet, polygon_set, grid)) {
        polygon_count = polygon_set->count;

        while (polygon_index < polygon_count &&
               packing_status == PACKING_OK) {
            normalize_polygon(&polygon_set->polygons[polygon_index]);
            polygon_index++;
        }

        if (packing_status == PACKING_OK) {
            calculate_all_polygons_areas(polygon_set);
        }

        if (packing_status == PACKING_OK) {
            context.order = sort_polygons_by_area(polygon_set);
        }

        if (packing_status == PACKING_OK && polygon_count > 0) {
            if (polygon_count > SIZE_MAX / sizeof(*context.current_placements)) {
                packing_status = PACKING_ERR_NO_MEM;
            } else {
                context.current_placements = calloc(polygon_count, sizeof(*context.current_placements));
                context.best_placements    = calloc(polygon_count, sizeof(*context.best_placements));

                if (context.current_placements == NULL ||
                    context.best_placements == NULL) {
                    packing_status = PACKING_ERR_NO_MEM;
                }
            }
        }

        if (packing_status == PACKING_OK) {
            context.sheet         = sheet;
            context.polygon_set   = polygon_set;
            context.grid          = grid;
            context.current_area  = 0.0;
            context.best_area     = 0.0;
            context.current_count = 0;
            context.best_count    = 0;
            context.best_found    = false;

            backtracking_search(0, &context);
        }

        if (packing_status == PACKING_OK) {
            if (!context.best_found) {
                packing_status = PACKING_ERR_INVALID_GEOMETRY;
            } else {
                result.placements       = context.best_placements;
                context.best_placements = NULL;
                result.count            = polygon_count;
                result.placed_count     = context.best_count;
                result.placed_area      = context.best_area;
                result.utilization      = calculate_utilization(sheet, result.placed_area);
            }
        }
    }

    free(context.order);
    free(context.current_placements);
    free(context.best_placements);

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
