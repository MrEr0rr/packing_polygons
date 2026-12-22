from pathlib import Path

from packing_api import PackingAPI, load_problem
from visualizer import save_result_png


BASE_DIR = Path(__file__).resolve().parent

JSON_PATH = BASE_DIR / "problem_statement_demo.json"
OUTPUT_PATH = BASE_DIR / "problem_statement_example.png"


def main():
    problem = load_problem(JSON_PATH)
    api = PackingAPI()

    result = api.run(problem, "bottom_left")

    save_result_png(
        problem,
        result,
        OUTPUT_PATH,
        show_grid=True,
        show_labels=False,
    )

    print(f"Image saved: {OUTPUT_PATH}")


if __name__ == "__main__":
    main()
