#include "packing.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static size_t tests_run = 0;
static size_t tests_failed = 0;

static bool nearly_equal(double actual, double expected)
{
    bool equal = false;

    if (isfinite(actual) && isfinite(expected)) {
        equal = fabs(actual - expected) <= 1e-9;
    }

    return equal;
}

static void run_test(const char *test_name, bool passed)
{
    tests_run++;

    if (passed) {
        printf("[PASS] %s\n", test_name);
    } else {
        printf("[FAIL] %s", test_name);
        if (packing_status != PACKING_OK) {
            printf(" (packing_status = %d)", (int)packing_status);
        }
        printf("\n");
        tests_failed++;
    }
}

static bool test_area_of_square(void)
{
    Point vertices[] = {
        {0.0, 0.0}, {4.0, 0.0}, {4.0, 4.0}, {0.0, 4.0}
    };
    Polygon polygon = {vertices, 4, 0.0, 0.0, 0.0, 0.0, 0.0};
    double area = 0.0;
    bool passed = false;

    packing_status = PACKING_OK;
    area = calculate_polygon_area(&polygon);
    passed = packing_status == PACKING_OK && nearly_equal(area, 16.0);

    return passed;
}

static bool test_area_of_concave_polygon(void)
{
    Point vertices[] = {
        {0.0, 0.0}, {4.0, 0.0}, {4.0, 1.0},
        {1.0, 1.0}, {1.0, 4.0}, {0.0, 4.0}
    };
    Polygon polygon = {vertices, 6, 0.0, 0.0, 0.0, 0.0, 0.0};
    double area = 0.0;
    bool passed = false;

    packing_status = PACKING_OK;
    area = calculate_polygon_area(&polygon);
    passed = packing_status == PACKING_OK && nearly_equal(area, 7.0);

    return passed;
}

static bool test_calculate_bounding_box(void)
{
    Point vertices[] = {
        {2.0, 3.0}, {7.0, 3.0}, {7.0, 9.0}, {2.0, 9.0}
    };
    Polygon polygon = {vertices, 4, 0.0, 0.0, 0.0, 0.0, 0.0};
    bool passed = false;

    packing_status = PACKING_OK;
    calculate_bounding_box(&polygon);
    passed = packing_status == PACKING_OK &&
             nearly_equal(polygon.min_x, 2.0) &&
             nearly_equal(polygon.min_y, 3.0) &&
             nearly_equal(polygon.max_x, 7.0) &&
             nearly_equal(polygon.max_y, 9.0);

    return passed;
}

static bool test_normalize_polygon(void)
{
    Point vertices[] = {
        {2.0, 3.0}, {5.0, 3.0}, {5.0, 7.0}, {2.0, 7.0}
    };
    Polygon polygon = {vertices, 4, 0.0, 0.0, 0.0, 0.0, 0.0};
    bool passed = false;

    packing_status = PACKING_OK;
    normalize_polygon(&polygon);
    passed = packing_status == PACKING_OK &&
             nearly_equal(vertices[0].x, 0.0) &&
             nearly_equal(vertices[0].y, 0.0) &&
             nearly_equal(vertices[1].x, 3.0) &&
             nearly_equal(vertices[1].y, 0.0) &&
             nearly_equal(vertices[2].x, 3.0) &&
             nearly_equal(vertices[2].y, 4.0) &&
             nearly_equal(vertices[3].x, 0.0) &&
             nearly_equal(vertices[3].y, 4.0) &&
             nearly_equal(polygon.min_x, 0.0) &&
             nearly_equal(polygon.min_y, 0.0);

    return passed;
}

static bool test_bounding_boxes_touch(void)
{
    Point first_vertices[] = {
        {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}
    };
    Point second_vertices[] = {
        {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}
    };
    Polygon first = {first_vertices, 4, 4.0, 0.0, 0.0, 2.0, 2.0};
    Polygon second = {second_vertices, 4, 4.0, 0.0, 0.0, 2.0, 2.0};
    bool intersects = false;
    bool passed = false;

    packing_status = PACKING_OK;
    intersects = bounding_boxes_intersect(&first, 0.0, 0.0,
                                         &second, 2.0, 0.0);
    passed = packing_status == PACKING_OK && intersects;

    return passed;
}

static bool test_bounding_boxes_disjoint(void)
{
    Point first_vertices[] = {
        {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}
    };
    Point second_vertices[] = {
        {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}
    };
    Polygon first = {first_vertices, 4, 4.0, 0.0, 0.0, 2.0, 2.0};
    Polygon second = {second_vertices, 4, 4.0, 0.0, 0.0, 2.0, 2.0};
    bool intersects = true;
    bool passed = false;

    packing_status = PACKING_OK;
    intersects = bounding_boxes_intersect(&first, 0.0, 0.0,
                                         &second, 2.1, 0.0);
    passed = packing_status == PACKING_OK && !intersects;

    return passed;
}

static bool test_point_inside_polygon(void)
{
    Point vertices[] = {
        {0.0, 0.0}, {4.0, 0.0}, {4.0, 4.0}, {0.0, 4.0}
    };
    Polygon polygon = {vertices, 4, 16.0, 0.0, 0.0, 4.0, 4.0};
    Point point = {2.0, 2.0};
    bool inside = false;
    bool passed = false;

    packing_status = PACKING_OK;
    inside = point_in_polygon(&point, &polygon, 0.0, 0.0);
    passed = packing_status == PACKING_OK && inside;

    return passed;
}

static bool test_point_outside_polygon(void)
{
    Point vertices[] = {
        {0.0, 0.0}, {4.0, 0.0}, {4.0, 4.0}, {0.0, 4.0}
    };
    Polygon polygon = {vertices, 4, 16.0, 0.0, 0.0, 4.0, 4.0};
    Point point = {5.0, 2.0};
    bool inside = true;
    bool passed = false;

    packing_status = PACKING_OK;
    inside = point_in_polygon(&point, &polygon, 0.0, 0.0);
    passed = packing_status == PACKING_OK && !inside;

    return passed;
}

static bool test_point_on_polygon_boundary(void)
{
    Point vertices[] = {
        {0.0, 0.0}, {4.0, 0.0}, {4.0, 4.0}, {0.0, 4.0}
    };
    Polygon polygon = {vertices, 4, 16.0, 0.0, 0.0, 4.0, 4.0};
    Point point = {0.0, 2.0};
    bool inside = false;
    bool passed = false;

    packing_status = PACKING_OK;
    inside = point_in_polygon(&point, &polygon, 0.0, 0.0);
    passed = packing_status == PACKING_OK && inside;

    return passed;
}

static bool test_intersecting_polygons(void)
{
    Point first_vertices[] = {
        {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}
    };
    Point second_vertices[] = {
        {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}
    };
    Polygon first = {first_vertices, 4, 4.0, 0.0, 0.0, 2.0, 2.0};
    Polygon second = {second_vertices, 4, 4.0, 0.0, 0.0, 2.0, 2.0};
    bool intersects = false;
    bool passed = false;

    packing_status = PACKING_OK;
    intersects = polygons_intersect(&first, 0.0, 0.0,
                                    &second, 1.0, 1.0);
    passed = packing_status == PACKING_OK && intersects;

    return passed;
}

static bool test_polygons_touch_by_edge(void)
{
    Point first_vertices[] = {
        {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}
    };
    Point second_vertices[] = {
        {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}
    };
    Polygon first = {first_vertices, 4, 4.0, 0.0, 0.0, 2.0, 2.0};
    Polygon second = {second_vertices, 4, 4.0, 0.0, 0.0, 2.0, 2.0};
    bool intersects = true;
    bool passed = false;

    packing_status = PACKING_OK;
    intersects = polygons_intersect(&first, 0.0, 0.0,
                                    &second, 2.0, 0.0);
    passed = packing_status == PACKING_OK && !intersects;

    return passed;
}

static bool test_polygons_touch_by_vertex(void)
{
    Point first_vertices[] = {
        {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}
    };
    Point second_vertices[] = {
        {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}
    };
    Polygon first = {first_vertices, 4, 4.0, 0.0, 0.0, 2.0, 2.0};
    Polygon second = {second_vertices, 4, 4.0, 0.0, 0.0, 2.0, 2.0};
    bool intersects = true;
    bool passed = false;

    packing_status = PACKING_OK;
    intersects = polygons_intersect(&first, 0.0, 0.0,
                                    &second, 2.0, 2.0);
    passed = packing_status == PACKING_OK && !intersects;

    return passed;
}

static bool test_one_polygon_inside_another(void)
{
    Point outer_vertices[] = {
        {0.0, 0.0}, {4.0, 0.0}, {4.0, 4.0}, {0.0, 4.0}
    };
    Point inner_vertices[] = {
        {0.0, 0.0}, {1.0, 0.0}, {1.0, 1.0}, {0.0, 1.0}
    };
    Polygon outer = {outer_vertices, 4, 16.0, 0.0, 0.0, 4.0, 4.0};
    Polygon inner = {inner_vertices, 4, 1.0, 0.0, 0.0, 1.0, 1.0};
    bool intersects = false;
    bool passed = false;

    packing_status = PACKING_OK;
    intersects = polygons_intersect(&outer, 0.0, 0.0,
                                    &inner, 1.0, 1.0);
    passed = packing_status == PACKING_OK && intersects;

    return passed;
}

static bool test_concave_polygon_notch(void)
{
    Point concave_vertices[] = {
        {0.0, 0.0}, {4.0, 0.0}, {4.0, 1.0},
        {1.0, 1.0}, {1.0, 4.0}, {0.0, 4.0}
    };
    Point square_vertices[] = {
        {0.0, 0.0}, {1.0, 0.0}, {1.0, 1.0}, {0.0, 1.0}
    };
    Polygon concave = {concave_vertices, 6, 7.0, 0.0, 0.0, 4.0, 4.0};
    Polygon square = {square_vertices, 4, 1.0, 0.0, 0.0, 1.0, 1.0};
    bool intersects = true;
    bool passed = false;

    packing_status = PACKING_OK;
    intersects = polygons_intersect(&concave, 0.0, 0.0,
                                    &square, 2.0, 2.0);
    passed = packing_status == PACKING_OK && !intersects;

    return passed;
}

static bool test_polygon_fits_sheet_with_edge_contact(void)
{
    Point vertices[] = {
        {0.0, 0.0}, {10.0, 0.0}, {10.0, 5.0}, {0.0, 5.0}
    };
    Polygon polygon = {vertices, 4, 50.0, 0.0, 0.0, 10.0, 5.0};
    Sheet sheet = {10.0, 5.0};
    bool inside = false;
    bool passed = false;

    packing_status = PACKING_OK;
    inside = is_polygon_inside_sheet(&polygon, 0.0, 0.0, &sheet);
    passed = packing_status == PACKING_OK && inside;

    return passed;
}

static bool test_polygon_outside_sheet(void)
{
    Point vertices[] = {
        {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}
    };
    Polygon polygon = {vertices, 4, 4.0, 0.0, 0.0, 2.0, 2.0};
    Sheet sheet = {10.0, 10.0};
    bool inside = true;
    bool passed = false;

    packing_status = PACKING_OK;
    inside = is_polygon_inside_sheet(&polygon, 9.0, 0.0, &sheet);
    passed = packing_status == PACKING_OK && !inside;

    return passed;
}

static bool test_validate_input_data(void)
{
    Point vertices[] = {
        {2.0, 3.0}, {5.0, 3.0}, {5.0, 7.0}, {2.0, 7.0}
    };
    Polygon polygons[] = {
        {vertices, 4, 0.0, 0.0, 0.0, 0.0, 0.0}
    };
    PolygonSet polygon_set = {polygons, 1};
    Sheet sheet = {20.0, 10.0};
    PlacementGrid grid = {1.0, 1.0};
    bool valid = false;
    bool passed = false;

    packing_status = PACKING_OK;
    valid = validate_input_data(&sheet, &polygon_set, &grid);
    passed = packing_status == PACKING_OK && valid &&
             nearly_equal(polygons[0].min_x, 2.0) &&
             nearly_equal(polygons[0].max_y, 7.0);

    return passed;
}

static bool test_validate_input_rejects_zero_grid_step(void)
{
    PolygonSet polygon_set = {NULL, 0};
    Sheet sheet = {20.0, 10.0};
    PlacementGrid grid = {0.0, 1.0};
    bool valid = true;
    bool passed = false;

    packing_status = PACKING_OK;
    valid = validate_input_data(&sheet, &polygon_set, &grid);
    passed = !valid && packing_status == PACKING_ERR_INVALID_GEOMETRY;

    return passed;
}

static bool test_calculate_all_polygon_areas(void)
{
    Point first_vertices[] = {
        {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}
    };
    Point second_vertices[] = {
        {0.0, 0.0}, {3.0, 0.0}, {3.0, 3.0}, {0.0, 3.0}
    };
    Polygon polygons[] = {
        {first_vertices, 4, 0.0, 0.0, 0.0, 0.0, 0.0},
        {second_vertices, 4, 0.0, 0.0, 0.0, 0.0, 0.0}
    };
    PolygonSet polygon_set = {polygons, 2};
    bool passed = false;

    packing_status = PACKING_OK;
    calculate_all_polygons_areas(&polygon_set);
    passed = packing_status == PACKING_OK &&
             nearly_equal(polygons[0].area, 4.0) &&
             nearly_equal(polygons[1].area, 9.0);

    return passed;
}

static bool test_sort_polygons_by_area(void)
{
    Polygon polygons[] = {
        {NULL, 0, 4.0, 0.0, 0.0, 0.0, 0.0},
        {NULL, 0, 9.0, 0.0, 0.0, 0.0, 0.0},
        {NULL, 0, 1.0, 0.0, 0.0, 0.0, 0.0}
    };
    PolygonSet polygon_set = {polygons, 3};
    size_t *order = NULL;
    bool passed = false;

    packing_status = PACKING_OK;
    order = sort_polygons_by_area(&polygon_set);
    passed = packing_status == PACKING_OK && order != NULL &&
             order[0] == 1 && order[1] == 0 && order[2] == 2;
    free(order);

    return passed;
}

static bool test_can_place_without_obstacles(void)
{
    Point vertices[] = {
        {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}
    };
    Polygon polygons[] = {
        {vertices, 4, 4.0, 0.0, 0.0, 2.0, 2.0}
    };
    PolygonSet polygon_set = {polygons, 1};
    Sheet sheet = {10.0, 10.0};
    bool can_place = false;
    bool passed = false;

    packing_status = PACKING_OK;
    can_place = can_place_polygon(&polygons[0], 0.0, 0.0,
                                  &sheet, &polygon_set, NULL, 0);
    passed = packing_status == PACKING_OK && can_place;

    return passed;
}

static bool test_can_place_touching_existing_polygon(void)
{
    Point first_vertices[] = {
        {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}
    };
    Point second_vertices[] = {
        {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}
    };
    Polygon polygons[] = {
        {first_vertices, 4, 4.0, 0.0, 0.0, 2.0, 2.0},
        {second_vertices, 4, 4.0, 0.0, 0.0, 2.0, 2.0}
    };
    PolygonSet polygon_set = {polygons, 2};
    Sheet sheet = {10.0, 10.0};
    Placement placements[] = {
        {1, 2.0, 0.0, true}
    };
    bool can_place = false;
    bool passed = false;

    packing_status = PACKING_OK;
    can_place = can_place_polygon(&polygons[0], 0.0, 0.0,
                                  &sheet, &polygon_set, placements, 1);
    passed = packing_status == PACKING_OK && can_place;

    return passed;
}

static bool test_can_place_rejects_overlap(void)
{
    Point first_vertices[] = {
        {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}
    };
    Point second_vertices[] = {
        {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}
    };
    Polygon polygons[] = {
        {first_vertices, 4, 4.0, 0.0, 0.0, 2.0, 2.0},
        {second_vertices, 4, 4.0, 0.0, 0.0, 2.0, 2.0}
    };
    PolygonSet polygon_set = {polygons, 2};
    Sheet sheet = {10.0, 10.0};
    Placement placements[] = {
        {1, 1.0, 0.0, true}
    };
    bool can_place = true;
    bool passed = false;

    packing_status = PACKING_OK;
    can_place = can_place_polygon(&polygons[0], 0.0, 0.0,
                                  &sheet, &polygon_set, placements, 1);
    passed = packing_status == PACKING_OK && !can_place;

    return passed;
}

static bool test_place_and_remove_polygon(void)
{
    Placement placements[1] = {
        {0, 0.0, 0.0, false}
    };
    bool passed = false;

    packing_status = PACKING_OK;
    place_polygon(placements, 0, 3, 2.5, 4.5);
    passed = packing_status == PACKING_OK && placements[0].placed &&
             placements[0].polygon_index == 3 &&
             nearly_equal(placements[0].x, 2.5) &&
             nearly_equal(placements[0].y, 4.5);

    if (passed) {
        remove_polygon(placements, 0);
        passed = packing_status == PACKING_OK && !placements[0].placed;
    }

    return passed;
}

static bool test_calculate_utilization(void)
{
    Sheet sheet = {10.0, 5.0};
    double utilization = 0.0;
    bool passed = false;

    packing_status = PACKING_OK;
    utilization = calculate_utilization(&sheet, 25.0);
    passed = packing_status == PACKING_OK && nearly_equal(utilization, 50.0);

    return passed;
}

static bool test_invalid_polygon_sets_error_status(void)
{
    double area = -1.0;
    bool passed = false;

    packing_status = PACKING_OK;
    area = calculate_polygon_area(NULL);
    passed = area == 0.0 && packing_status == PACKING_ERR_INVALID_ARG;

    return passed;
}

int main(void)
{
    printf("Geometry and control module tests\n");
    printf("=================================\n");

    run_test("Площадь квадрата", test_area_of_square());
    run_test("Площадь невыпуклого многоугольника", test_area_of_concave_polygon());
    run_test("Расчёт ограничивающего прямоугольника", test_calculate_bounding_box());
    run_test("Нормализация многоугольника", test_normalize_polygon());
    run_test("Ограничивающие прямоугольники касаются", test_bounding_boxes_touch());
    run_test("Ограничивающие прямоугольники раздельны", test_bounding_boxes_disjoint());
    run_test("Точка внутри многоугольника", test_point_inside_polygon());
    run_test("Точка снаружи многоугольника", test_point_outside_polygon());
    run_test("Точка на границе многоугольника", test_point_on_polygon_boundary());
    run_test("Пересечение внутренних областей", test_intersecting_polygons());
    run_test("Касание многоугольников по ребру", test_polygons_touch_by_edge());
    run_test("Касание многоугольников в вершине", test_polygons_touch_by_vertex());
    run_test("Полное вложение одного многоугольника", test_one_polygon_inside_another());
    run_test("Проверка свободной выемки невыпуклого многоугольника", test_concave_polygon_notch());
    run_test("Многоугольник касается границ листа", test_polygon_fits_sheet_with_edge_contact());
    run_test("Многоугольник выходит за границы листа", test_polygon_outside_sheet());
    run_test("Проверка корректных входных данных", test_validate_input_data());
    run_test("Отклонение нулевого шага сетки", test_validate_input_rejects_zero_grid_step());
    run_test("Расчёт площадей всех многоугольников", test_calculate_all_polygon_areas());
    run_test("Сортировка индексов по убыванию площади", test_sort_polygons_by_area());
    run_test("Размещение без препятствий", test_can_place_without_obstacles());
    run_test("Размещение с касанием другой детали", test_can_place_touching_existing_polygon());
    run_test("Запрет размещения с пересечением", test_can_place_rejects_overlap());
    run_test("Добавление и отмена размещения", test_place_and_remove_polygon());
    run_test("Расчёт коэффициента использования листа", test_calculate_utilization());
    run_test("Установка статуса при некорректном аргументе", test_invalid_polygon_sets_error_status());

    printf("=================================\n");
    printf("Всего тестов: %zu\n", tests_run);
    printf("Успешно:      %zu\n", tests_run - tests_failed);
    printf("Ошибок:       %zu\n", tests_failed);

    return tests_failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
