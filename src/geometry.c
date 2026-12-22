#include "packing.h"

#include <float.h>
#include <math.h>

typedef struct {
    long double x;
    long double y;
} GeometryPoint;

enum {
    POINT_OUTSIDE = -1,
    POINT_ON_BOUNDARY = 0,
    POINT_INSIDE = 1
};

static bool validate_polygon(const Polygon *polygon);

static GeometryPoint get_translated_vertex(const Polygon *polygon,
                                           size_t vertex_index,
                                           double offset_x,
                                           double offset_y);

static int get_orientation_sign(GeometryPoint first,
                                GeometryPoint second,
                                GeometryPoint third);

static bool is_point_on_segment(GeometryPoint point,
                                GeometryPoint first,
                                GeometryPoint second);

static int locate_point_in_polygon(long double point_x,
                                   long double point_y,
                                   const Polygon *polygon,
                                   double offset_x,
                                   double offset_y);

static long double calculate_signed_area_twice(const Polygon *polygon);

static bool segments_have_overlapping_interiors(GeometryPoint first_start,
                                                GeometryPoint first_end,
                                                GeometryPoint second_start,
                                                GeometryPoint second_end,
                                                int first_polygon_orientation,
                                                int second_polygon_orientation);


static bool validate_polygon(const Polygon *polygon) {
    bool is_valid = false;
    size_t vertex_index = 0;

    if (packing_status == PACKING_OK) {
        if (polygon == NULL || polygon->vertices == NULL) {
            packing_status = PACKING_ERR_INVALID_ARG;
        } else if (polygon->vertex_count < 3) {
            packing_status = PACKING_ERR_DEGENERATE_POLYGON;
        } else {
            while (vertex_index < polygon->vertex_count && packing_status == PACKING_OK) {
                if (!isfinite(polygon->vertices[vertex_index].x) ||
                    !isfinite(polygon->vertices[vertex_index].y)) {
                    packing_status = PACKING_ERR_INVALID_GEOMETRY;
                }
                vertex_index++;
            }

            if (packing_status == PACKING_OK) {
                is_valid = true;
            }
        }
    }

    return is_valid;
}


static GeometryPoint get_translated_vertex(const Polygon *polygon,
                                           size_t vertex_index,
                                           double offset_x,
                                           double offset_y) {
    GeometryPoint translated_point = {0.0L, 0.0L};

    if (packing_status == PACKING_OK) {
        translated_point.x = (long double)polygon->vertices[vertex_index].x +
                             (long double)offset_x;
        translated_point.y = (long double)polygon->vertices[vertex_index].y +
                             (long double)offset_y;

        if (!isfinite(translated_point.x) || !isfinite(translated_point.y)) {
            packing_status = PACKING_ERR_INVALID_GEOMETRY;
        }
    }

    return translated_point;
}


static int get_orientation_sign(GeometryPoint first,
                                GeometryPoint second,
                                GeometryPoint third) {
    int orientation = 0;
    long double first_dx = 0.0L;
    long double first_dy = 0.0L;
    long double second_dx = 0.0L;
    long double second_dy = 0.0L;
    long double first_product = 0.0L;
    long double second_product = 0.0L;
    long double cross_product = 0.0L;
    long double tolerance = 0.0L;

    if (packing_status == PACKING_OK) {
        first_dx = second.x - first.x;
        first_dy = second.y - first.y;
        second_dx = third.x - first.x;
        second_dy = third.y - first.y;

        first_product = first_dx * second_dy;
        second_product = first_dy * second_dx;
        cross_product = first_product - second_product;
        tolerance = 64.0L * LDBL_EPSILON *
                    (fabsl(first_product) + fabsl(second_product));

        if (!isfinite(first_dx) || !isfinite(first_dy) ||
            !isfinite(second_dx) || !isfinite(second_dy) ||
            !isfinite(first_product) || !isfinite(second_product) ||
            !isfinite(cross_product) || !isfinite(tolerance)) {
            packing_status = PACKING_ERR_INVALID_GEOMETRY;
        } else if (cross_product > tolerance) {
            orientation = 1;
        } else if (cross_product < -tolerance) {
            orientation = -1;
        }
    }

    return orientation;
}


static bool is_point_on_segment(GeometryPoint point,
                                GeometryPoint first,
                                GeometryPoint second) {
    bool is_on_segment = false;
    int orientation = 0;
    long double x_scale = 0.0L;
    long double y_scale = 0.0L;
    long double x_tolerance = 0.0L;
    long double y_tolerance = 0.0L;
    long double minimum_x = 0.0L;
    long double maximum_x = 0.0L;
    long double minimum_y = 0.0L;
    long double maximum_y = 0.0L;

    if (packing_status == PACKING_OK) {
        orientation = get_orientation_sign(first, second, point);

        if (packing_status == PACKING_OK && orientation == 0) {
            x_scale = fabsl(point.x);
            if (fabsl(first.x) > x_scale) {
                x_scale = fabsl(first.x);
            }
            if (fabsl(second.x) > x_scale) {
                x_scale = fabsl(second.x);
            }

            y_scale = fabsl(point.y);
            if (fabsl(first.y) > y_scale) {
                y_scale = fabsl(first.y);
            }
            if (fabsl(second.y) > y_scale) {
                y_scale = fabsl(second.y);
            }

            x_tolerance = 64.0L * LDBL_EPSILON * x_scale;
            y_tolerance = 64.0L * LDBL_EPSILON * y_scale;

            minimum_x = first.x < second.x ? first.x : second.x;
            maximum_x = first.x > second.x ? first.x : second.x;
            minimum_y = first.y < second.y ? first.y : second.y;
            maximum_y = first.y > second.y ? first.y : second.y;

            is_on_segment = point.x >= minimum_x - x_tolerance &&
                            point.x <= maximum_x + x_tolerance &&
                            point.y >= minimum_y - y_tolerance &&
                            point.y <= maximum_y + y_tolerance;
        }
    }

    return is_on_segment;
}


static int locate_point_in_polygon(long double point_x,
                                   long double point_y,
                                   const Polygon *polygon,
                                   double offset_x,
                                   double offset_y) {
    int location = POINT_OUTSIDE;
    bool inside = false;
    bool on_boundary = false;
    size_t vertex_index = 0;

    if (packing_status == PACKING_OK) {
        if (!isfinite(point_x) || !isfinite(point_y) ||
            !isfinite(offset_x) || !isfinite(offset_y)) {
            packing_status = PACKING_ERR_INVALID_GEOMETRY;
        } else {
            while (vertex_index < polygon->vertex_count &&
                   !on_boundary && packing_status == PACKING_OK) {
                size_t next_vertex_index = 0;
                GeometryPoint first_vertex = {0.0L, 0.0L};
                GeometryPoint second_vertex = {0.0L, 0.0L};

                if (vertex_index + 1 < polygon->vertex_count) {
                    next_vertex_index = vertex_index + 1;
                }

                first_vertex = get_translated_vertex(polygon, vertex_index,
                                                     offset_x, offset_y);
                second_vertex = get_translated_vertex(polygon, next_vertex_index,
                                                      offset_x, offset_y);

                if (packing_status == PACKING_OK) {
                    GeometryPoint test_point = {point_x, point_y};

                    if (is_point_on_segment(test_point, first_vertex, second_vertex)) {
                        on_boundary = true;
                    } else if ((first_vertex.y > point_y) !=
                               (second_vertex.y > point_y)) {
                        long double intersection_x =
                            first_vertex.x +
                            (point_y - first_vertex.y) *
                                (second_vertex.x - first_vertex.x) /
                                (second_vertex.y - first_vertex.y);

                        if (!isfinite(intersection_x)) {
                            packing_status = PACKING_ERR_INVALID_GEOMETRY;
                        } else if (intersection_x > point_x) {
                            inside = !inside;
                        }
                    }
                }

                vertex_index++;
            }

            if (packing_status == PACKING_OK) {
                if (on_boundary) {
                    location = POINT_ON_BOUNDARY;
                } else if (inside) {
                    location = POINT_INSIDE;
                }
            }
        }
    }

    return location;
}


static long double calculate_signed_area_twice(const Polygon *polygon) {
    long double signed_area_twice = 0.0L;
    long double origin_x = 0.0L;
    long double origin_y = 0.0L;
    size_t vertex_index = 0;

    if (packing_status == PACKING_OK) {
        origin_x = (long double)polygon->vertices[0].x;
        origin_y = (long double)polygon->vertices[0].y;

        while (vertex_index < polygon->vertex_count && packing_status == PACKING_OK) {
            size_t next_vertex_index = 0;
            long double first_x = 0.0L;
            long double first_y = 0.0L;
            long double second_x = 0.0L;
            long double second_y = 0.0L;
            long double cross_product = 0.0L;

            if (vertex_index + 1 < polygon->vertex_count) {
                next_vertex_index = vertex_index + 1;
            }

            first_x = (long double)polygon->vertices[vertex_index].x - origin_x;
            first_y = (long double)polygon->vertices[vertex_index].y - origin_y;
            second_x = (long double)polygon->vertices[next_vertex_index].x - origin_x;
            second_y = (long double)polygon->vertices[next_vertex_index].y - origin_y;
            cross_product = first_x * second_y - second_x * first_y;

            if (!isfinite(first_x) || !isfinite(first_y) ||
                !isfinite(second_x) || !isfinite(second_y) ||
                !isfinite(cross_product)) {
                packing_status = PACKING_ERR_INVALID_GEOMETRY;
            } else {
                signed_area_twice += cross_product;
                if (!isfinite(signed_area_twice)) {
                    packing_status = PACKING_ERR_INVALID_GEOMETRY;
                }
            }

            vertex_index++;
        }

        if (packing_status == PACKING_OK && signed_area_twice == 0.0L) {
            packing_status = PACKING_ERR_DEGENERATE_POLYGON;
        }
    }

    return signed_area_twice;
}


static bool segments_have_overlapping_interiors(GeometryPoint first_start,
                                                GeometryPoint first_end,
                                                GeometryPoint second_start,
                                                GeometryPoint second_end,
                                                int first_polygon_orientation,
                                                int second_polygon_orientation) {
    bool have_overlapping_interiors = false;
    int first_side = 0;
    int second_side = 0;
    int third_side = 0;
    int fourth_side = 0;
    long double first_dx = 0.0L;
    long double first_dy = 0.0L;
    long double second_dx = 0.0L;
    long double second_dy = 0.0L;
    long double direction_dot_product = 0.0L;

    if (packing_status == PACKING_OK) {
        first_side = get_orientation_sign(first_start, first_end, second_start);
        second_side = get_orientation_sign(first_start, first_end, second_end);
        third_side = get_orientation_sign(second_start, second_end, first_start);
        fourth_side = get_orientation_sign(second_start, second_end, first_end);

        if (packing_status == PACKING_OK) {
            if (first_side * second_side < 0 && third_side * fourth_side < 0) {
                have_overlapping_interiors = true;
            } else if (first_side == 0 && second_side == 0 &&
                       third_side == 0 && fourth_side == 0) {
                long double first_minimum = 0.0L;
                long double first_maximum = 0.0L;
                long double second_minimum = 0.0L;
                long double second_maximum = 0.0L;
                long double overlap_start = 0.0L;
                long double overlap_end = 0.0L;

                first_dx = first_end.x - first_start.x;
                first_dy = first_end.y - first_start.y;
                second_dx = second_end.x - second_start.x;
                second_dy = second_end.y - second_start.y;
                direction_dot_product = first_dx * second_dx + first_dy * second_dy;

                if (!isfinite(first_dx) || !isfinite(first_dy) ||
                    !isfinite(second_dx) || !isfinite(second_dy) ||
                    !isfinite(direction_dot_product)) {
                    packing_status = PACKING_ERR_INVALID_GEOMETRY;
                } else {
                    if (fabsl(first_dx) >= fabsl(first_dy)) {
                        first_minimum = first_start.x < first_end.x ?
                                        first_start.x : first_end.x;
                        first_maximum = first_start.x > first_end.x ?
                                        first_start.x : first_end.x;
                        second_minimum = second_start.x < second_end.x ?
                                         second_start.x : second_end.x;
                        second_maximum = second_start.x > second_end.x ?
                                         second_start.x : second_end.x;
                    } else {
                        first_minimum = first_start.y < first_end.y ?
                                        first_start.y : first_end.y;
                        first_maximum = first_start.y > first_end.y ?
                                        first_start.y : first_end.y;
                        second_minimum = second_start.y < second_end.y ?
                                         second_start.y : second_end.y;
                        second_maximum = second_start.y > second_end.y ?
                                         second_start.y : second_end.y;
                    }

                    overlap_start = first_minimum > second_minimum ?
                                    first_minimum : second_minimum;
                    overlap_end = first_maximum < second_maximum ?
                                  first_maximum : second_maximum;

                    if (overlap_end > overlap_start &&
                        first_polygon_orientation * second_polygon_orientation *
                            direction_dot_product > 0.0L) {
                        have_overlapping_interiors = true;
                    }
                }
            }
        }
    }

    return have_overlapping_interiors;
}


double calculate_polygon_area(const Polygon *polygon) {
    double area = 0.0;
    long double signed_area_twice = 0.0L;
    long double absolute_area = 0.0L;

    if (packing_status == PACKING_OK) {
        if (validate_polygon(polygon)) {
            signed_area_twice = calculate_signed_area_twice(polygon);

            if (packing_status == PACKING_OK) {
                absolute_area = fabsl(signed_area_twice) / 2.0L;

                if (!isfinite(absolute_area) || absolute_area > (long double)DBL_MAX) {
                    packing_status = PACKING_ERR_INVALID_GEOMETRY;
                } else {
                    area = (double)absolute_area;
                    if (area == 0.0) {
                        packing_status = PACKING_ERR_INVALID_GEOMETRY;
                    }
                }
            }
        }
    }

    return area;
}


void calculate_bounding_box(Polygon *polygon) {
    size_t vertex_index = 0;
    double minimum_x = 0.0;
    double minimum_y = 0.0;
    double maximum_x = 0.0;
    double maximum_y = 0.0;

    if (packing_status == PACKING_OK) {
        if (validate_polygon(polygon)) {
            minimum_x = polygon->vertices[0].x;
            minimum_y = polygon->vertices[0].y;
            maximum_x = polygon->vertices[0].x;
            maximum_y = polygon->vertices[0].y;
            vertex_index = 1;

            while (vertex_index < polygon->vertex_count && packing_status == PACKING_OK) {
                if (polygon->vertices[vertex_index].x < minimum_x) {
                    minimum_x = polygon->vertices[vertex_index].x;
                }
                if (polygon->vertices[vertex_index].y < minimum_y) {
                    minimum_y = polygon->vertices[vertex_index].y;
                }
                if (polygon->vertices[vertex_index].x > maximum_x) {
                    maximum_x = polygon->vertices[vertex_index].x;
                }
                if (polygon->vertices[vertex_index].y > maximum_y) {
                    maximum_y = polygon->vertices[vertex_index].y;
                }
                vertex_index++;
            }

            if (packing_status == PACKING_OK) {
                polygon->min_x = minimum_x;
                polygon->min_y = minimum_y;
                polygon->max_x = maximum_x;
                polygon->max_y = maximum_y;
            }
        }
    }
}


void normalize_polygon(Polygon *polygon) {
    size_t vertex_index = 0;
    long double normalized_x = 0.0L;
    long double normalized_y = 0.0L;
    double original_minimum_x = 0.0;
    double original_minimum_y = 0.0;

    if (packing_status == PACKING_OK) {
        if (validate_polygon(polygon)) {
            calculate_bounding_box(polygon);

            if (packing_status == PACKING_OK) {
                original_minimum_x = polygon->min_x;
                original_minimum_y = polygon->min_y;

                while (vertex_index < polygon->vertex_count && packing_status == PACKING_OK) {
                    normalized_x = (long double)polygon->vertices[vertex_index].x -
                                   (long double)original_minimum_x;
                    normalized_y = (long double)polygon->vertices[vertex_index].y -
                                   (long double)original_minimum_y;

                    if (!isfinite(normalized_x) || !isfinite(normalized_y) ||
                        normalized_x > (long double)DBL_MAX ||
                        normalized_x < -(long double)DBL_MAX ||
                        normalized_y > (long double)DBL_MAX ||
                        normalized_y < -(long double)DBL_MAX) {
                        packing_status = PACKING_ERR_INVALID_GEOMETRY;
                    }
                    vertex_index++;
                }

                if (packing_status == PACKING_OK) {
                    vertex_index = 0;
                    while (vertex_index < polygon->vertex_count && packing_status == PACKING_OK) {
                        polygon->vertices[vertex_index].x =
                            (double)((long double)polygon->vertices[vertex_index].x -
                                     (long double)original_minimum_x);
                        polygon->vertices[vertex_index].y =
                            (double)((long double)polygon->vertices[vertex_index].y -
                                     (long double)original_minimum_y);
                        vertex_index++;
                    }

                    if (packing_status == PACKING_OK) {
                        calculate_bounding_box(polygon);
                    }
                }
            }
        }
    }
}


// Касание ограничивающих прямоугольников также считается пересечением.
bool bounding_boxes_intersect(const Polygon *first,
                              double first_x,
                              double first_y,
                              const Polygon *second,
                              double second_x,
                              double second_y) {
    bool do_bounding_boxes_intersect = false;
    long double first_minimum_x = 0.0L;
    long double first_minimum_y = 0.0L;
    long double first_maximum_x = 0.0L;
    long double first_maximum_y = 0.0L;
    long double second_minimum_x = 0.0L;
    long double second_minimum_y = 0.0L;
    long double second_maximum_x = 0.0L;
    long double second_maximum_y = 0.0L;

    if (packing_status == PACKING_OK) {
        if (!validate_polygon(first) || !validate_polygon(second)) {
            /* validate_polygon устанавливает глобальный код ошибки. */
        } else if (!isfinite(first_x) || !isfinite(first_y) ||
                   !isfinite(second_x) || !isfinite(second_y)) {
            packing_status = PACKING_ERR_INVALID_GEOMETRY;
        } else if (!isfinite(first->min_x) || !isfinite(first->min_y) ||
                   !isfinite(first->max_x) || !isfinite(first->max_y) ||
                   !isfinite(second->min_x) || !isfinite(second->min_y) ||
                   !isfinite(second->max_x) || !isfinite(second->max_y) ||
                   first->min_x > first->max_x || first->min_y > first->max_y ||
                   second->min_x > second->max_x || second->min_y > second->max_y) {
            packing_status = PACKING_ERR_INVALID_GEOMETRY;
        } else {
            first_minimum_x = (long double)first->min_x + (long double)first_x;
            first_minimum_y = (long double)first->min_y + (long double)first_y;
            first_maximum_x = (long double)first->max_x + (long double)first_x;
            first_maximum_y = (long double)first->max_y + (long double)first_y;
            second_minimum_x = (long double)second->min_x + (long double)second_x;
            second_minimum_y = (long double)second->min_y + (long double)second_y;
            second_maximum_x = (long double)second->max_x + (long double)second_x;
            second_maximum_y = (long double)second->max_y + (long double)second_y;

            if (!isfinite(first_minimum_x) || !isfinite(first_minimum_y) ||
                !isfinite(first_maximum_x) || !isfinite(first_maximum_y) ||
                !isfinite(second_minimum_x) || !isfinite(second_minimum_y) ||
                !isfinite(second_maximum_x) || !isfinite(second_maximum_y)) {
                packing_status = PACKING_ERR_INVALID_GEOMETRY;
            } else {
                do_bounding_boxes_intersect =
                    !(first_maximum_x < second_minimum_x ||
                      second_maximum_x < first_minimum_x ||
                      first_maximum_y < second_minimum_y ||
                      second_maximum_y < first_minimum_y);
            }
        }
    }

    return do_bounding_boxes_intersect;
}


// Точка на границе считается принадлежащей многоугольнику.
bool point_in_polygon(const Point *point,
                      const Polygon *polygon,
                      double offset_x,
                      double offset_y) {
    bool is_inside = false;
    int point_location = POINT_OUTSIDE;

    if (packing_status == PACKING_OK) {
        if (point == NULL) {
            packing_status = PACKING_ERR_INVALID_ARG;
        } else if (!isfinite(point->x) || !isfinite(point->y) ||
                   !isfinite(offset_x) || !isfinite(offset_y)) {
            packing_status = PACKING_ERR_INVALID_GEOMETRY;
        } else if (validate_polygon(polygon)) {
            point_location = locate_point_in_polygon((long double)point->x,
                                                      (long double)point->y,
                                                      polygon, offset_x, offset_y);
            if (packing_status == PACKING_OK) {
                is_inside = point_location != POINT_OUTSIDE;
            }
        }
    }

    return is_inside;
}


// Возвращает true только при пересечении внутренних областей; касание границ допустимо.
bool polygons_intersect(const Polygon *first,
                        double first_x,
                        double first_y,
                        const Polygon *second,
                        double second_x,
                        double second_y) {
    bool do_polygons_intersect = false;
    bool bounding_boxes_overlap = false;
    size_t first_edge_index = 0;
    size_t second_edge_index = 0;
    size_t vertex_index = 0;
    int first_polygon_orientation = 0;
    int second_polygon_orientation = 0;
    long double first_signed_area_twice = 0.0L;
    long double second_signed_area_twice = 0.0L;

    if (packing_status == PACKING_OK) {
        if (!validate_polygon(first) || !validate_polygon(second)) {
            /* validate_polygon устанавливает глобальный код ошибки. */
        } else if (!isfinite(first_x) || !isfinite(first_y) ||
                   !isfinite(second_x) || !isfinite(second_y)) {
            packing_status = PACKING_ERR_INVALID_GEOMETRY;
        } else {
            bounding_boxes_overlap = bounding_boxes_intersect(first, first_x, first_y,
                                                              second, second_x, second_y);

            if (packing_status == PACKING_OK && bounding_boxes_overlap) {
                first_signed_area_twice = calculate_signed_area_twice(first);
                second_signed_area_twice = calculate_signed_area_twice(second);

                if (packing_status == PACKING_OK) {
                    first_polygon_orientation = first_signed_area_twice > 0.0L ? 1 : -1;
                    second_polygon_orientation = second_signed_area_twice > 0.0L ? 1 : -1;

                    while (first_edge_index < first->vertex_count &&
                           !do_polygons_intersect && packing_status == PACKING_OK) {
                        size_t first_next_vertex_index = 0;
                        GeometryPoint first_edge_start = {0.0L, 0.0L};
                        GeometryPoint first_edge_end = {0.0L, 0.0L};

                        if (first_edge_index + 1 < first->vertex_count) {
                            first_next_vertex_index = first_edge_index + 1;
                        }

                        first_edge_start = get_translated_vertex(first, first_edge_index,
                                                                 first_x, first_y);
                        first_edge_end = get_translated_vertex(first, first_next_vertex_index,
                                                               first_x, first_y);
                        second_edge_index = 0;

                        while (second_edge_index < second->vertex_count &&
                               !do_polygons_intersect && packing_status == PACKING_OK) {
                            size_t second_next_vertex_index = 0;
                            GeometryPoint second_edge_start = {0.0L, 0.0L};
                            GeometryPoint second_edge_end = {0.0L, 0.0L};

                            if (second_edge_index + 1 < second->vertex_count) {
                                second_next_vertex_index = second_edge_index + 1;
                            }

                            second_edge_start = get_translated_vertex(second, second_edge_index,
                                                                     second_x, second_y);
                            second_edge_end = get_translated_vertex(second, second_next_vertex_index,
                                                                   second_x, second_y);

                            if (packing_status == PACKING_OK) {
                                do_polygons_intersect = segments_have_overlapping_interiors(
                                    first_edge_start, first_edge_end,
                                    second_edge_start, second_edge_end,
                                    first_polygon_orientation, second_polygon_orientation);
                            }

                            second_edge_index++;
                        }

                        first_edge_index++;
                    }

                    vertex_index = 0;
                    while (vertex_index < first->vertex_count &&
                           !do_polygons_intersect && packing_status == PACKING_OK) {
                        GeometryPoint test_vertex = get_translated_vertex(first, vertex_index,
                                                                          first_x, first_y);

                        if (packing_status == PACKING_OK) {
                            int location = locate_point_in_polygon(test_vertex.x, test_vertex.y,
                                                                   second, second_x, second_y);
                            if (location == POINT_INSIDE) {
                                do_polygons_intersect = true;
                            }
                        }
                        vertex_index++;
                    }

                    vertex_index = 0;
                    while (vertex_index < second->vertex_count &&
                           !do_polygons_intersect && packing_status == PACKING_OK) {
                        GeometryPoint test_vertex = get_translated_vertex(second, vertex_index,
                                                                          second_x, second_y);

                        if (packing_status == PACKING_OK) {
                            int location = locate_point_in_polygon(test_vertex.x, test_vertex.y,
                                                                   first, first_x, first_y);
                            if (location == POINT_INSIDE) {
                                do_polygons_intersect = true;
                            }
                        }
                        vertex_index++;
                    }
                }
            }
        }
    }

    if (packing_status != PACKING_OK) {
        do_polygons_intersect = false;
    }

    return do_polygons_intersect;
}


bool is_polygon_inside_sheet(const Polygon *polygon,
                             double x,
                             double y,
                             const Sheet *sheet) {
    bool is_inside_sheet = false;
    size_t vertex_index = 0;

    if (packing_status == PACKING_OK) {
        if (sheet == NULL) {
            packing_status = PACKING_ERR_INVALID_ARG;
        } else if (!isfinite(sheet->width) || !isfinite(sheet->height) ||
                   !isfinite(x) || !isfinite(y) ||
                   sheet->width <= 0.0 || sheet->height <= 0.0) {
            packing_status = PACKING_ERR_INVALID_GEOMETRY;
        } else if (validate_polygon(polygon)) {
            is_inside_sheet = true;

            while (vertex_index < polygon->vertex_count &&
                   is_inside_sheet && packing_status == PACKING_OK) {
                GeometryPoint translated_point = get_translated_vertex(polygon, vertex_index,
                                                                        x, y);

                if (packing_status == PACKING_OK &&
                    (translated_point.x < 0.0L || translated_point.y < 0.0L ||
                     translated_point.x > (long double)sheet->width ||
                     translated_point.y > (long double)sheet->height)) {
                    is_inside_sheet = false;
                }
                vertex_index++;
            }
        }
    }

    if (packing_status != PACKING_OK) {
        is_inside_sheet = false;
    }

    return is_inside_sheet;
}
