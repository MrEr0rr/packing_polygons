#include "packing.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define DEMO_POLYGON_COUNT 6
#define EXPECTED_PLACED_COUNT 5
#define EXPECTED_PLACED_AREA 24.0

static const char *packing_status_message(PackingStatus status)
{
    const char *message = "Неизвестная ошибка";

    if (status == PACKING_OK) {
        message = "успешно";
    } else if (status == PACKING_ERR_NO_MEM) {
        message = "недостаточно памяти";
    } else if (status == PACKING_ERR_INVALID_ARG) {
        message = "некорректный аргумент";
    } else if (status == PACKING_ERR_DEGENERATE_POLYGON) {
        message = "вырожденный многоугольник";
    } else if (status == PACKING_ERR_INVALID_GEOMETRY) {
        message = "некорректная геометрия";
    }

    return message;
}

/*
 * Создаёт шесть деталей:
 * четыре квадрата 2x2, один прямоугольник 4x2 и один треугольник
 * с ограничивающим прямоугольником 2x2.
 * Первые пять деталей занимают лист 6x4 целиком, треугольник лишний.
 */
static void initialize_demo_polygons(Point vertex_storage[DEMO_POLYGON_COUNT][4],
                                     Polygon polygons[DEMO_POLYGON_COUNT],
                                     PolygonSet *polygon_set)
{
    size_t polygon_index = 0;

    while (polygon_index < 4) {
        vertex_storage[polygon_index][0] = (Point){0.0, 0.0};
        vertex_storage[polygon_index][1] = (Point){2.0, 0.0};
        vertex_storage[polygon_index][2] = (Point){2.0, 2.0};
        vertex_storage[polygon_index][3] = (Point){0.0, 2.0};

        polygons[polygon_index] = (Polygon){
            vertex_storage[polygon_index], 4, 0.0,
            0.0, 0.0, 0.0, 0.0
        };

        polygon_index++;
    }

    vertex_storage[4][0] = (Point){0.0, 0.0};
    vertex_storage[4][1] = (Point){4.0, 0.0};
    vertex_storage[4][2] = (Point){4.0, 2.0};
    vertex_storage[4][3] = (Point){0.0, 2.0};
    polygons[4] = (Polygon){
        vertex_storage[4], 4, 0.0,
        0.0, 0.0, 0.0, 0.0
    };

    vertex_storage[5][0] = (Point){0.0, 0.0};
    vertex_storage[5][1] = (Point){2.0, 0.0};
    vertex_storage[5][2] = (Point){0.0, 2.0};
    polygons[5] = (Polygon){
        vertex_storage[5], 3, 0.0,
        0.0, 0.0, 0.0, 0.0
    };

    polygon_set->polygons = polygons;
    polygon_set->count = DEMO_POLYGON_COUNT;
}

static bool result_matches_demo_case(const PackingResult *result)
{
    bool matches = false;
    size_t polygon_index = 0;
    size_t placed_count = 0;
    double area = 0.0;

    if (result != NULL && result->placements != NULL &&
        result->count == DEMO_POLYGON_COUNT) {
        while (polygon_index < result->count) {
            if (result->placements[polygon_index].placed) {
                placed_count++;
            }
            polygon_index++;
        }

        area = result->placed_area;
        matches = placed_count == EXPECTED_PLACED_COUNT &&
                  result->placed_count == EXPECTED_PLACED_COUNT &&
                  isfinite(area) && fabs(area - EXPECTED_PLACED_AREA) <= 1e-9 &&
                  isfinite(result->utilization) &&
                  fabs(result->utilization - 100.0) <= 1e-9 &&
                  !result->placements[5].placed;
    }

    return matches;
}

static void print_packing_result(const char *algorithm_name,
                                 const PackingResult *result,
                                 PackingStatus status)
{
    size_t polygon_index = 0;

    printf("\n%s\n", algorithm_name);
    printf("----------------------------------------\n");

    if (status == PACKING_OK && result != NULL) {
        printf("Результат: успешно\n");
        printf("Размещено деталей: %zu из %zu\n",
               result->placed_count, result->count);
        printf("Суммарная площадь: %.2f\n", result->placed_area);
        printf("Использование листа: %.2f%%\n", result->utilization);
        printf("Координаты переноса (x, y):\n");

        while (polygon_index < result->count) {
            const Placement *placement =
                &result->placements[polygon_index];

            if (placement->placed) {
                printf("  Деталь %zu: (%.2f, %.2f)\n",
                       polygon_index + 1,
                       placement->x,
                       placement->y);
            } else {
                printf("  Деталь %zu: пропущена\n", polygon_index + 1);
            }

            polygon_index++;
        }
    } else {
        printf("Ошибка: %s (код %d)\n",
               packing_status_message(status), (int)status);
    }
}

int main(void)
{
    const Sheet sheet = {6.0, 4.0};
    const PlacementGrid grid = {2.0, 2.0};

    Point bottom_left_vertex_storage[DEMO_POLYGON_COUNT][4] = {0};
    Point backtracking_vertex_storage[DEMO_POLYGON_COUNT][4] = {0};
    Polygon bottom_left_polygons[DEMO_POLYGON_COUNT] = {0};
    Polygon backtracking_polygons[DEMO_POLYGON_COUNT] = {0};
    PolygonSet bottom_left_set = {0};
    PolygonSet backtracking_set = {0};

    PackingResult bottom_left_result = {0};
    PackingResult backtracking_result = {0};
    PackingStatus bottom_left_status = PACKING_OK;
    PackingStatus backtracking_status = PACKING_OK;
    bool bottom_left_passed = false;
    bool backtracking_passed = false;

    initialize_demo_polygons(bottom_left_vertex_storage,
                             bottom_left_polygons,
                             &bottom_left_set);
    initialize_demo_polygons(backtracking_vertex_storage,
                             backtracking_polygons,
                             &backtracking_set);

    printf("Демонстрация алгоритмов раскроя\n");
    printf("Лист: %.0f x %.0f; шаг сетки: %.0f x %.0f\n",
           sheet.width, sheet.height, grid.dx, grid.dy);
    printf("Детали: 4 квадрата 2x2, прямоугольник 4x2 и\n");
    printf("        треугольник с bounding box 2x2.\n");
    printf("Ожидаемый результат: разместить 5 деталей площадью 24,\n");
    printf("а треугольник пропустить.\n");

    bottom_left_result =
        run_bottom_left_algorithm(&sheet, &bottom_left_set, &grid);
    bottom_left_status = packing_status;
    bottom_left_passed = bottom_left_status == PACKING_OK &&
                         result_matches_demo_case(&bottom_left_result);
    print_packing_result("Bottom-Left", &bottom_left_result,
                         bottom_left_status);

    backtracking_result =
        run_backtracking(&sheet, &backtracking_set, &grid);
    backtracking_status = packing_status;
    backtracking_passed = backtracking_status == PACKING_OK &&
                          result_matches_demo_case(&backtracking_result);
    print_packing_result("Backtracking", &backtracking_result,
                         backtracking_status);

    printf("\nПроверка демонстрационного случая\n");
    printf("Bottom-Left:  %s\n", bottom_left_passed ? "PASS" : "FAIL");
    printf("Backtracking: %s\n", backtracking_passed ? "PASS" : "FAIL");

    free(bottom_left_result.placements);
    free(backtracking_result.placements);

    return bottom_left_passed && backtracking_passed
               ? EXIT_SUCCESS
               : EXIT_FAILURE;
}
