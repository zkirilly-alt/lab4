import csv

import matplotlib.pyplot as plt
from matplotlib.ticker import FixedLocator, FuncFormatter, NullLocator


with open("benchmark.csv", encoding="utf-8", newline="") as file:
    rows = list(csv.DictReader(file))

sizes = [int(row["elements"]) for row in rows]
groups = [
    ("Базовые операции", [
        ("insert_ms", "Вставка"),
        ("search_ms", "Поиск"),
        ("remove_ms", "Удаление"),
    ]),
    ("Операции над деревом", [
        ("balance_ms", "Балансировка"),
        ("thread_ms", "Прошивка"),
        ("map_ms", "map"),
        ("where_ms", "where"),
        ("reduce_ms", "reduce"),
    ]),
]

figure, axes = plt.subplots(1, 2, figsize=(12, 5), layout="constrained")
figure.suptitle("Время работы бинарного дерева поиска")

for axis, (title, series) in zip(axes, groups):
    for (column, label), marker in zip(series, ["o", "s", "^", "D", "P"]):
        times = [float(row[column]) for row in rows]
        axis.plot(sizes, times, marker=marker, label=label)

    axis.set_title(title)
    axis.set_xscale("log")
    axis.set_yscale("log")
    axis.xaxis.set_major_locator(FixedLocator(sizes))
    axis.xaxis.set_minor_locator(NullLocator())
    axis.xaxis.set_major_formatter(FuncFormatter(lambda value, _: f"{int(value):,}".replace(",", " ")))
    axis.tick_params(axis="x", labelrotation=25)
    axis.set_xlabel("Количество элементов")
    axis.set_ylabel("Время, мс")
    axis.grid(alpha=0.25)
    axis.legend()

figure.savefig("benchmark.png", dpi=160)
