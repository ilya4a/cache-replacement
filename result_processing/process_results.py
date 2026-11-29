"""Validate existing results and regenerate the LaTeX section and its figures."""

import csv
import sys
from pathlib import Path

from experiment_data import load_results
from report_text import render


def plot_series(series, hot_size, directory):
    import matplotlib

    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.ticker import MaxNLocator, PercentFormatter

    plt.rcParams.update({
        "font.family": "DejaVu Sans", "font.size": 9.5,
        "axes.spines.top": False, "axes.spines.right": False,
    })
    for scenario, panels in series.items():
        single = scenario == "single_scan"
        field = "retained" if single else "hot_rate"
        fig, axes = plt.subplots(1, len(panels), figsize=(7.3, 3.1), sharey=True, squeeze=False)
        fig.subplots_adjust(left=.125, right=.98, bottom=.29, top=.88, wspace=.17)
        for ax, (capacity, pairs) in zip(axes[0], panels.items()):
            blocks = [pair.block for pair in pairs]
            lru = [getattr(pair.lru, field) for pair in pairs]
            twoq = [getattr(pair.twoq, field) for pair in pairs]
            if not single:
                lru = [float(rate * 100) for rate in lru]
                twoq = [float(rate * 100) for rate in twoq]
            ax.plot(blocks, lru, "o-", label="LRU", color="#15616d",
                    markersize=4.5, linewidth=1.6, zorder=2)
            ax.plot(blocks, twoq, "s--", label="2Q", color="#a94219",
                    markerfacecolor="none", markersize=6, linewidth=1.4, zorder=3)
            ax.set_title(f"Ёмкость {capacity} стр.", pad=8)
            ax.set_xticks(sorted({blocks[0], blocks[-1]} |
                                 {tick for tick in (capacity, 2 * capacity)
                                  if blocks[0] < tick < blocks[-1]}))
            ax.tick_params(length=3, pad=3)
            ax.grid(axis="y", color="#d9dfe1", linewidth=.65)
            ax.set_axisbelow(True)
            if single:
                ax.set_ylim(-.75, hot_size + .9)
                ax.yaxis.set_major_locator(MaxNLocator(nbins=5, integer=True))
            else:
                ax.set_ylim(-3, 105)
                ax.set_yticks([0, 25, 50, 75, 100])
                ax.yaxis.set_major_formatter(PercentFormatter(xmax=100, decimals=0))
        xlabel = "Длина прохода, страниц" if single else "Длина блока, страниц"
        ylabel = "Страницы группы в кэше" if single else "Доля попаданий по группе"
        fig.supxlabel(xlabel, x=.55, y=.13)
        fig.supylabel(ylabel, x=.012, y=.585)
        handles, labels = axes[0][0].get_legend_handles_labels()
        fig.legend(handles, labels, loc="lower center", ncol=2, bbox_to_anchor=(.55, .014),
                   frameon=False)
        fig.savefig(directory / f"{scenario}.png", dpi=240)
        plt.close(fig)


def main():
    script_directory = Path(__file__).resolve().parent
    root = script_directory.parent
    try:
        metadata, configs, hot_size, series = load_results(root / "results")
        template = (script_directory / "main_part.template.tex").read_text(encoding="utf-8")
        section = render(template, metadata, configs, hot_size, series)
        report_dir = root / "report"
        figures = report_dir / "figures"
        figures.mkdir(parents=True, exist_ok=True)
        plot_series(series, hot_size, figures)
        (report_dir / "main_part.tex").write_text(section, encoding="utf-8")
    except ImportError as error:
        print(f"{error}. Установите зависимости: python3 -m pip install -r "
              "result_processing/requirements.txt", file=sys.stderr)
        return 1
    except (OSError, ValueError, KeyError, TypeError, csv.Error) as error:
        print(f"Ошибка подготовки отчёта: {error}", file=sys.stderr)
        return 1
    print("Отчёт: report/main_part.tex")
    return 0


if __name__ == "__main__":
    sys.exit(main())
