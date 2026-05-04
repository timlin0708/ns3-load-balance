import argparse
from pathlib import Path

import pandas as pd
import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation
from matplotlib.widgets import Button


def load_data(ue_path: Path, bs_path: Path):
    ue_df = pd.read_csv(ue_path)
    bs_df = pd.read_csv(bs_path)

    required_ue_cols = {"time", "ueId", "x", "y", "z", "servingCellId", "servingBsIndex"}
    required_bs_cols = {"time", "bsIndex", "cellId", "x", "y", "z", "load"}

    if not required_ue_cols.issubset(ue_df.columns):
        missing = required_ue_cols - set(ue_df.columns)
        raise ValueError(f"ue_trace.csv 缺少欄位: {missing}")

    if not required_bs_cols.issubset(bs_df.columns):
        missing = required_bs_cols - set(bs_df.columns)
        raise ValueError(f"bs_load.csv 缺少欄位: {missing}")

    ue_df = ue_df.sort_values(["time", "ueId"]).reset_index(drop=True)
    bs_df = bs_df.sort_values(["time", "bsIndex"]).reset_index(drop=True)

    return ue_df, bs_df


def build_time_frames(ue_df: pd.DataFrame, bs_df: pd.DataFrame):
    ue_frames = {t: g.copy() for t, g in ue_df.groupby("time")}
    bs_frames = {t: g.copy() for t, g in bs_df.groupby("time")}

    all_times = sorted(set(ue_frames.keys()) & set(bs_frames.keys()))
    if not all_times:
        raise ValueError("找不到共同時間點，請確認兩個 CSV 的 time 欄位一致。")

    return all_times, ue_frames, bs_frames


def main():
    parser = argparse.ArgumentParser(description="Visualize NS-3 UE movement and base station load.")
    parser.add_argument(
        "--ue",
        type=str,
        default="/home/ns3/my-ns3-project/output/ue_trace.csv",
        help="Path to ue_trace.csv",
    )
    parser.add_argument(
        "--bs",
        type=str,
        default="/home/ns3/my-ns3-project/output/bs_load.csv",
        help="Path to bs_load.csv",
    )
    parser.add_argument(
        "--interval",
        type=int,
        default=500,
        help="Animation interval in milliseconds",
    )
    parser.add_argument(
        "--trail",
        type=int,
        default=0,
        help="Show last N positions for each UE as trail. 0 = off",
    )
    parser.add_argument(
        "--xlim",
        type=float,
        nargs=2,
        default=[0, 1000],
        help="Scene x-axis range, e.g. --xlim 0 1000",
    )
    parser.add_argument(
        "--ylim",
        type=float,
        nargs=2,
        default=[0, 1000],
        help="Scene y-axis range, e.g. --ylim 0 1000",
    )
    args = parser.parse_args()

    ue_path = Path(args.ue)
    bs_path = Path(args.bs)

    if not ue_path.exists():
        raise FileNotFoundError(f"找不到檔案: {ue_path}")
    if not bs_path.exists():
        raise FileNotFoundError(f"找不到檔案: {bs_path}")

    ue_df, bs_df = load_data(ue_path, bs_path)
    all_times, ue_frames, bs_frames = build_time_frames(ue_df, bs_df)

    first_t = all_times[0]
    bs_init = bs_frames[first_t].sort_values("bsIndex")
    bs_ids = bs_init["bsIndex"].tolist()
    bs_x = bs_init["x"].to_numpy()
    bs_y = bs_init["y"].to_numpy()

    ue_ids = sorted(ue_df["ueId"].unique().tolist())

    valid_serving_bs = ue_df[ue_df["servingBsIndex"] >= 0]["servingBsIndex"]
    if len(valid_serving_bs) > 0:
        max_bs_id = int(max(bs_df["bsIndex"].max(), valid_serving_bs.max()))
    else:
        max_bs_id = int(bs_df["bsIndex"].max())

    cmap = plt.cm.get_cmap("tab10", max_bs_id + 1)

    fig = plt.figure(figsize=(13, 7))
    gs = fig.add_gridspec(1, 2, width_ratios=[3, 2], left=0.06, right=0.98, top=0.90, bottom=0.18)

    ax_scene = fig.add_subplot(gs[0, 0])
    ax_load = fig.add_subplot(gs[0, 1])

    fig.suptitle("NS-3 UE Mobility and Base Station Load", fontsize=14)

    ax_scene.set_title("UE Movement")
    ax_scene.set_xlim(args.xlim[0], args.xlim[1])
    ax_scene.set_ylim(args.ylim[0], args.ylim[1])
    ax_scene.set_xlabel("X")
    ax_scene.set_ylabel("Y")
    ax_scene.grid(True, alpha=0.3)

    ax_scene.scatter(bs_x, bs_y, s=220, marker="^", label="Base Stations")
    for _, row in bs_init.iterrows():
        ax_scene.text(row["x"] + 10, row["y"] + 10, f"BS{int(row['bsIndex'])}", fontsize=9)

    ue_scatter = ax_scene.scatter([], [], s=40)

    trail_lines = {}
    if args.trail > 0:
        for ue_id in ue_ids:
            (line,) = ax_scene.plot([], [], linewidth=1, alpha=0.5)
            trail_lines[ue_id] = line

    time_text = ax_scene.text(
        0.02, 0.98, "", transform=ax_scene.transAxes, va="top", fontsize=11
    )

    state_text = ax_scene.text(
        0.02, 0.93, "", transform=ax_scene.transAxes, va="top", fontsize=10
    )

    ax_scene.legend(loc="upper right")

    ax_load.set_title("Base Station Load")
    ax_load.set_xlabel("Base Station ID")
    ax_load.set_ylabel("Connected UE Count")

    current_bs = bs_frames[first_t].sort_values("bsIndex")
    loads0 = current_bs["load"].to_numpy()
    bars = ax_load.bar([f"BS{i}" for i in bs_ids], loads0)
    ax_load.set_ylim(0, max(5, int(bs_df["load"].max()) + 2))

    load_text = ax_load.text(
        0.02, 0.98, "", transform=ax_load.transAxes, va="top", fontsize=10
    )

    state = {
        "frame_idx": 0,
        "paused": False,
    }

    def get_color_for_bs(bs_index: int):
        if bs_index < 0:
            return "gray"
        return cmap(bs_index)

    def draw_frame(frame_idx):
        t = all_times[frame_idx]
        ue_now = ue_frames[t].sort_values("ueId")
        bs_now = bs_frames[t].sort_values("bsIndex")

        x = ue_now["x"].to_numpy()
        y = ue_now["y"].to_numpy()
        serving = ue_now["servingBsIndex"].astype(int).to_numpy()
        colors = [get_color_for_bs(s) for s in serving]

        ue_scatter.set_offsets(list(zip(x, y)))
        ue_scatter.set_color(colors)

        loads = bs_now["load"].to_numpy()
        for bar, load in zip(bars, loads):
            bar.set_height(load)

        time_text.set_text(f"Time = {t:.1f} s")
        state_text.set_text("Paused" if state["paused"] else "Playing")
        load_text.set_text(
            " | ".join([f"BS{int(bs)}={int(ld)}" for bs, ld in zip(bs_now["bsIndex"], loads)])
        )

        artists = [ue_scatter, time_text, state_text, load_text, *bars]

        if args.trail > 0:
            hist_times = [tt for tt in all_times if tt <= t]
            hist_times = hist_times[-args.trail:]

            trail_map = {ue_id: {"x": [], "y": [], "serving": None} for ue_id in ue_ids}
            for ht in hist_times:
                hist_frame = ue_frames[ht]
                for _, row in hist_frame.iterrows():
                    uid = int(row["ueId"])
                    trail_map[uid]["x"].append(row["x"])
                    trail_map[uid]["y"].append(row["y"])
                    trail_map[uid]["serving"] = int(row["servingBsIndex"])

            for ue_id, line in trail_lines.items():
                tx = trail_map[ue_id]["x"]
                ty = trail_map[ue_id]["y"]
                line.set_data(tx, ty)
                serving_bs = trail_map[ue_id]["serving"]
                if serving_bs is not None:
                    line.set_color(get_color_for_bs(serving_bs))
                artists.append(line)

        fig.canvas.draw_idle()
        return artists

    def update(_):
        if not state["paused"]:
            state["frame_idx"] = (state["frame_idx"] + 1) % len(all_times)
        return draw_frame(state["frame_idx"])

    ax_prev = fig.add_axes([0.30, 0.05, 0.12, 0.07])
    ax_pause = fig.add_axes([0.44, 0.05, 0.12, 0.07])
    ax_next = fig.add_axes([0.58, 0.05, 0.12, 0.07])

    btn_prev = Button(ax_prev, "Prev 1s")
    btn_pause = Button(ax_pause, "Pause")
    btn_next = Button(ax_next, "Next 1s")

    def find_prev_second_index(current_idx):
        current_time = all_times[current_idx]
        target_time = current_time - 1.0

        candidates = [i for i, t in enumerate(all_times) if t <= target_time]
        if candidates:
            return candidates[-1]
        return 0

    def find_next_second_index(current_idx):
        current_time = all_times[current_idx]
        target_time = current_time + 1.0

        candidates = [i for i, t in enumerate(all_times) if t >= target_time]
        if candidates:
            return candidates[0]
        return len(all_times) - 1

    def on_prev(_event):
        state["paused"] = True
        btn_pause.label.set_text("Play")
        state["frame_idx"] = find_prev_second_index(state["frame_idx"])
        draw_frame(state["frame_idx"])

    def on_pause(_event):
        state["paused"] = not state["paused"]
        btn_pause.label.set_text("Play" if state["paused"] else "Pause")
        draw_frame(state["frame_idx"])

    def on_next(_event):
        state["paused"] = True
        btn_pause.label.set_text("Play")
        state["frame_idx"] = find_next_second_index(state["frame_idx"])
        draw_frame(state["frame_idx"])

    btn_prev.on_clicked(on_prev)
    btn_pause.on_clicked(on_pause)
    btn_next.on_clicked(on_next)

    def on_key(event):
        if event.key == " ":
            on_pause(None)
        elif event.key == "left":
            on_prev(None)
        elif event.key == "right":
            on_next(None)

    fig.canvas.mpl_connect("key_press_event", on_key)

    draw_frame(state["frame_idx"])

    anim = FuncAnimation(
        fig,
        update,
        frames=len(all_times),
        interval=args.interval,
        blit=False,
        repeat=True,
    )

    plt.show()


if __name__ == "__main__":
    main()