#ifndef PACKING_H
#define PACKING_H

#include <stdbool.h>
#include <stddef.h>

#define PACKING_OK                     0 // операция выполнена успешно
#define PACKING_ERR_NO_MEM             1 // недостаточно памяти / ошибка выделения памяти
#define PACKING_ERR_INVALID_ARG        2 // передан некорректный аргумент 
#define PACKING_ERR_DEGENERATE_POLYGON 3 // обнаружен вырожденный многоугольник
#define PACKING_ERR_INVALID_GEOMETRY   4 // некорректная геометрия

typedef short PackingStatus;

extern PackingStatus packing_status;

typedef struct {
    double x;
    double y;
} Point;

typedef struct {
    Point  *vertices;
    size_t vertex_count;

    double area; 

    double min_x;
    double min_y;
    double max_x;
    double max_y;
} Polygon;

typedef struct {
    Polygon *polygons;
    size_t  count;
} PolygonSet;

typedef struct {
    double width;
    double height;
} Sheet;

typedef struct {
    double dx;
    double dy;
} PlacementGrid;

typedef struct {
    size_t polygon_index;
    double x;
    double y;
    bool   placed;
} Placement;

typedef struct {
    Placement *placements;
    size_t    count;
    size_t    placed_count;
    double    placed_area;
    double    utilization;
} PackingResult;

typedef struct {
    const Sheet         *sheet;
    const PolygonSet    *polygon_set;
    const PlacementGrid *grid;

    size_t              *order;
    Placement           *current_placements;
    Placement           *best_placements;

    double              current_area;
    double              best_area;

    size_t              current_count;
    size_t              best_count;

    bool                best_found;
} BacktrackingContext;

// общие геометрические функции (geometry.c)

double calculate_polygon_area(const Polygon *polygon);

void calculate_bounding_box(Polygon *polygon);

void normalize_polygon(Polygon *polygon);

bool bounding_boxes_intersect(
    const Polygon  *first,
    double         first_x,
    double         first_y,
    const Polygon  *second,
    double         second_x,
    double         second_y  
);

bool point_in_polygon(
    const Point   *point,
    const Polygon *polygon,
    double        offset_x,
    double        offset_y    
);

bool polygons_intersect(
    const Polygon  *first,
    double         first_x,
    double         first_y,
    const Polygon  *second,
    double         second_x,
    double         second_y  
);

bool is_polygon_inside_sheet(
    const Polygon *polygon,
    double        x,
    double        y,
    const Sheet   *sheet   
);

// общие функции подготовки данных и управления размещением (control.c)

bool validate_input_data(
    const Sheet         *sheet,
    const PolygonSet    *polygon_set,
    const PlacementGrid *grid
);

void calculate_all_polygons_areas(PolygonSet *polygon_set);

size_t *sort_polygons_by_area(const PolygonSet *polygon_set);

bool can_place_polygon(
    const Polygon    *polygon,
    double           x,
    double           y,
    const Sheet      *sheet,
    const PolygonSet *polygon_set,
    const Placement  *placements,
    size_t           placement_count
);

void place_polygon(
    Placement *placements,
    size_t    placement_index,
    size_t    polygon_index,
    double    x,
    double    y    
);

void remove_polygon(
    Placement *placements,
    size_t    placement_index    
);

double calculate_utilization(
    const Sheet *sheet,
    double      placed_area    
);

// эвристический алгоритм (bottom_left.c)

PackingResult run_bottom_left_algorithm(
    const Sheet         *sheet,
    PolygonSet          *polygon_set,
    const PlacementGrid *grid    
);

// алгоритм поиска с возвращением (backtracking.c)

PackingResult run_backtracking(
    const Sheet         *sheet,
    PolygonSet          *polygon_set,
    const PlacementGrid *grid    
);

void backtracking_search(
    size_t              polygon_index,
    BacktrackingContext *context    
);

bool is_better_solution(
    double current_area,
    size_t current_count,
    double best_area,
    size_t best_count    
);

void save_best_solution(BacktrackingContext *context);

#endif
