"""Evaluate a checkpoint on the official test split."""

from __future__ import annotations

import argparse
import json
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import torch
from sklearn.metrics import (
    accuracy_score,
    classification_report,
    confusion_matrix,
    f1_score,
)
from torch.utils.data import DataLoader

from src.data.dataset import build_datasets
from src.models.build import build_model


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Evaluate on the test split")
    parser.add_argument("--checkpoint", required=True)
    parser.add_argument("--data-dir", default="data")
    parser.add_argument("--batch-size", type=int, default=64)
    parser.add_argument("--num-workers", type=int, default=0)
    parser.add_argument("--val-ratio", type=float, default=0.15)
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--reports-dir", default="reports")
    parser.add_argument(
        "--tta", action="store_true", help="average logits with a horizontal flip"
    )
    return parser.parse_args()


def main() -> None:
    args = parse_args()
    device = torch.device("cuda" if torch.cuda.is_available() else "cpu")

    checkpoint = torch.load(args.checkpoint, map_location=device, weights_only=False)
    class_names: list[str] = checkpoint["class_names"]
    image_size: int = checkpoint.get("image_size", 224)

    model = build_model(checkpoint["backbone"], len(class_names), pretrained=False)
    model.load_state_dict(checkpoint["model_state"])
    model.to(device).eval()

    _, _, test_ds, _ = build_datasets(
        data_dir=args.data_dir,
        image_size=image_size,
        val_ratio=args.val_ratio,
        seed=args.seed,
    )
    loader = DataLoader(
        test_ds, batch_size=args.batch_size, shuffle=False, num_workers=args.num_workers
    )

    preds: list[int] = []
    targets: list[int] = []
    correct3 = 0
    total = 0

    with torch.inference_mode():
        for images, labels in loader:
            images = images.to(device)
            logits = model(images)
            if args.tta:
                logits = (logits + model(torch.flip(images, dims=[3]))) / 2
            preds.extend(logits.argmax(dim=1).cpu().tolist())
            targets.extend(labels.tolist())
            top3 = logits.topk(3, dim=1).indices.cpu()
            correct3 += top3.eq(labels.view(-1, 1)).any(dim=1).sum().item()
            total += labels.size(0)

    metrics = {
        "samples": total,
        "top1": accuracy_score(targets, preds),
        "top3": correct3 / max(total, 1),
        "macro_f1": f1_score(targets, preds, average="macro", zero_division=0),
        "tta": args.tta,
    }

    reports_dir = Path(args.reports_dir)
    reports_dir.mkdir(parents=True, exist_ok=True)
    (reports_dir / "test_metrics.json").write_text(
        json.dumps(metrics, indent=2), encoding="utf-8"
    )
    (reports_dir / "classification_report.txt").write_text(
        classification_report(
            targets,
            preds,
            labels=list(range(len(class_names))),
            target_names=class_names,
            digits=4,
            zero_division=0,
        ),
        encoding="utf-8",
    )

    cm = confusion_matrix(targets, preds, labels=list(range(len(class_names))))
    fig, ax = plt.subplots(figsize=(14, 12))
    image = ax.imshow(cm, interpolation="nearest", cmap="Blues")
    fig.colorbar(image, ax=ax)
    ax.set(
        xticks=range(len(class_names)),
        yticks=range(len(class_names)),
        xticklabels=class_names,
        yticklabels=class_names,
        xlabel="Predicted",
        ylabel="True",
        title="Confusion matrix (test)",
    )
    plt.setp(ax.get_xticklabels(), rotation=90, fontsize=7)
    plt.setp(ax.get_yticklabels(), fontsize=7)
    fig.tight_layout()
    fig.savefig(reports_dir / "confusion_matrix.png", dpi=200)
    plt.close(fig)

    print(json.dumps(metrics, indent=2))
    print(f"saved to {reports_dir}")


if __name__ == "__main__":
    main()