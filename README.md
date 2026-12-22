# Polygon Packing

Библиотека на языке C для размещения простых многоугольников произвольной формы на прямоугольном листе.

## Возможности

- Размещение многоугольников без вращения, отражения и масштабирования.
- Ограничение координат переноса шагами заданной сетки.
- Проверка геометрических пересечений.
- Разрешение касания границ многоугольников и листа.
- Эвристический алгоритм Bottom-Left.
- Алгоритм полного перебора с возвратом Backtracking.
- Python-интерфейс через ctypes.
- Визуализация результатов средствами Matplotlib.
- Пакетное тестирование и сравнение алгоритмов.

## Требования

- Linux
- CMake версии 3.16 или новее
- Компилятор C (GCC или Clang)
- Python 3.10 или новее
- Matplotlib

## Установка и сборка

Клонирование репозитория:

```bash
git clone https://github.com/MrEr0rr/packing_polygons.git
cd packing_polygons
```

Создание виртуального окружения:

```bash
python3 -m venv .venv
source .venv/bin/activate
```

Установка зависимостей:

```bash
python -m pip install -r requirements.txt
```

## Сборка C-библиотеки

Конфигурация проекта:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
```

Сборка:

```bash
cmake --build build --parallel
```

Запуск тестов:

```bash
ctest --test-dir build --output-on-failure
```

После сборки динамическая библиотека для Python находится в `build/libpacking.so`.

## Запуск

### Демонстрационная визуализация

```bash
python3 run_comparison.py
```

Используется файл `problem_statement_demo.json`.
Изображение сохраняется в `problem_statement_example.png`.

### Сравнение алгоритмов

```bash
python3 run_benchmarks.py
```

Скрипт запускает Bottom-Left и Backtracking на тестовых наборах из 3, 5, 7, 10, 15, 20 и 50 многоугольников.

Результаты сохраняются в:
- `benchmark_results.csv` — числовые показатели экспериментов.
- `benchmark_comparisons/` — изображения сравнения алгоритмов.

Для одного запуска алгоритма установлен лимит времени 120 секунд.

