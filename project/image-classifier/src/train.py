"""Train a fine-grained pet breed classifier."""

from __future__ import annotations

import argparse
import csv
import json
import random
from pathlib import Path

import numpy as np
import torch
import yaml
from sklearn.metrics import f1_score
from torch import nn
from torch.optim import AdamW
from torch.optim.lr_scheduler import CosineAnnealingLR
from torch.utils.tensorboard import SummaryWriter

from src.data.dataset import build_loaders
from src.models.build import build_model


def parse_args() -> argparse.Namespace:
    pre = argparse.ArgumentParser(add_help=False)
    pre.add_argument("--config", default=None)
    known, _ = pre.parse_known_args()

    cfg: dict = {}
    if known.config:
        with open(known.config, encoding="utf-8") as f:
            cfg = yaml.safe_load(f) or {}

    parser = argparse.ArgumentParser(description="Train a pet breed classifier")
    parser.add_argument("--config", default=known.config)
    parser.add_argument("--data-dir", default=cfg.get("data_dir", "data"))
    parser.add_argument("--output-dir", default=cfg.get("output_dir", "outputs/resnet18"))
    parser.add_argument("--backbone", default=cfg.get("backbone", "resnet18"))
    parser.add_argument("--epochs", type=int, default=cfg.get("epochs", 15))
    parser.add_argument("--freeze-epochs", type=int, default=cfg.get("freeze_epochs", 3))
    parser.add_argument("--batch-size", type=int, default=cfg.get("batch_size", 32))
    parser.add_argument("--lr", type=float, default=cfg.get("lr", 3e-4))
    parser.add_argument("--weight-decay", type=float, default=cfg.get("weight_decay", 0.01))
    parser.add_argument("--num-workers", type=int, default=cfg.get("num_workers", 0))
    parser.add_argument("--seed", type=int, default=cfg.get("seed", 42))
    parser.add_argument("--image-size", type=int, default=cfg.get("image_size", 224))
    parser.add_argument("--val-ratio", type=float, default=cfg.get("val_ratio", 0.15))
    parser.add_argument(
        "--label-smoothing", type=float, default=cfg.get("label_smoothing", 0.1)
    )
    parser.add_argument(
        "--strong-aug", action="store_true", default=cfg.get("strong_aug", False)
    )
    parser.add_argument(
        "--mixup-alpha", type=float, default=cfg.get("mixup_alpha", 0.0)
    )
    return parser.parse_args()


def set_seed(seed: int) -> None:
    random.seed(seed)
    np.random.seed(seed)
    torch.manual_seed(seed)
    torch.cuda.manual_seed_all(seed)


def is_head(name: str) -> bool:
    return name.startswith(("fc.", "classifier."))


def set_backbone_trainable(model: nn.Module, trainable: bool) -> None:
    for name, param in model.named_parameters():
        param.requires_grad = trainable or is_head(name)


def run_epoch(
    model: nn.Module,
    loader,
    criterion: nn.Module,
    device: torch.device,
    optimizer: AdamW | None = None,
    scaler=None,
    frozen_backbone: bool = False,
    mixup_alpha: float = 0.0,
) -> dict[str, float]:
    training = optimizer is not None
    model.train(training)

    # Keep BatchNorm statistics fixed while the backbone is frozen.
    if training and frozen_backbone:
        for module in model.modules():
            if isinstance(module, nn.BatchNorm2d):
                module.eval()

    total_loss = 0.0
    total = 0
    correct1 = 0
    correct3 = 0
    all_preds: list[int] = []
    all_targets: list[int] = []

    for images, targets in loader:
        images = images.to(device, non_blocking=True)
        targets = targets.to(device, non_blocking=True)

        with torch.set_grad_enabled(training):
            with torch.autocast(device_type=device.type, enabled=device.type == "cuda"):
                if training and mixup_alpha > 0:
                    lam = float(np.random.beta(mixup_alpha, mixup_alpha))
                    perm = torch.randperm(images.size(0), device=device)
                    mixed = lam * images + (1.0 - lam) * images[perm]
                    logits = model(mixed)
                    loss = lam * criterion(logits, targets) + (1.0 - lam) * criterion(
                        logits, targets[perm]
                    )
                else:
                    logits = model(images)
                    loss = criterion(logits, targets)

            if training:
                optimizer.zero_grad(set_to_none=True)
                if scaler is not None:
                    scaler.scale(loss).backward()
                    scaler.step(optimizer)
                    scaler.update()
                else:
                    loss.backward()
                    optimizer.step()

        batch_size = images.size(0)
        total_loss += loss.item() * batch_size
        total += batch_size

        top3 = logits.topk(3, dim=1).indices
        correct1 += (top3[:, 0] == targets).sum().item()
        correct3 += top3.eq(targets.view(-1, 1)).any(dim=1).sum().item()
        all_preds.extend(top3[:, 0].detach().cpu().tolist())
        all_targets.extend(targets.detach().cpu().tolist())

    return {
        "loss": total_loss / max(total, 1),
        "top1": correct1 / max(total, 1),
        "top3": correct3 / max(total, 1),
        "macro_f1": f1_score(all_targets, all_preds, average="macro", zero_division=0),
    }


def main() -> None:
    args = parse_args()
    set_seed(args.seed)

    device = torch.device("cuda" if torch.cuda.is_available() else "cpu")
    output_dir = Path(args.output_dir)
    output_dir.mkdir(parents=True, exist_ok=True)

    train_loader, val_loader, _, class_names = build_loaders(
        data_dir=args.data_dir,
        image_size=args.image_size,
        val_ratio=args.val_ratio,
        batch_size=args.batch_size,
        num_workers=args.num_workers,
        seed=args.seed,
        pin_memory=device.type == "cuda",
        strong_aug=args.strong_aug,
    )
    (output_dir / "classes.json").write_text(
        json.dumps(class_names, ensure_ascii=False, indent=2), encoding="utf-8"
    )

    model = build_model(args.backbone, num_classes=len(class_names), pretrained=True)
    model.to(device)

    criterion = nn.CrossEntropyLoss(label_smoothing=args.label_smoothing)
    head_params = [p for n, p in model.named_parameters() if is_head(n)]
    backbone_params = [p for n, p in model.named_parameters() if not is_head(n)]
    optimizer = AdamW(
        [
            {"params": backbone_params, "lr": args.lr * 0.1},
            {"params": head_params, "lr": args.lr},
        ],
        weight_decay=args.weight_decay,
    )
    scheduler = CosineAnnealingLR(optimizer, T_max=max(args.epochs, 1))
    scaler = torch.amp.GradScaler("cuda") if device.type == "cuda" else None
    writer = SummaryWriter(log_dir=str(output_dir / "tb"))

    history_path = output_dir / "history.csv"
    with open(history_path, "w", newline="", encoding="utf-8") as f:
        csv.writer(f).writerow(
            [
                "epoch",
                "lr",
                "train_loss",
                "train_top1",
                "train_macro_f1",
                "val_loss",
                "val_top1",
                "val_top3",
                "val_macro_f1",
            ]
        )

    best_f1 = -1.0
    print(f"device={device}  train={len(train_loader.dataset)}  "
          f"val={len(val_loader.dataset)}  classes={len(class_names)}")

    for epoch in range(args.epochs):
        frozen = epoch < args.freeze_epochs
        set_backbone_trainable(model, not frozen)

        train_metrics = run_epoch(
            model,
            train_loader,
            criterion,
            device,
            optimizer,
            scaler,
            frozen,
            mixup_alpha=args.mixup_alpha,
        )
        val_metrics = run_epoch(model, val_loader, criterion, device)
        scheduler.step()

        lr = optimizer.param_groups[-1]["lr"]
        print(
            f"epoch {epoch + 1:02d}/{args.epochs}  frozen={frozen}  "
            f"train loss={train_metrics['loss']:.4f} top1={train_metrics['top1']:.4f}  "
            f"val loss={val_metrics['loss']:.4f} top1={val_metrics['top1']:.4f} "
            f"top3={val_metrics['top3']:.4f} f1={val_metrics['macro_f1']:.4f}"
        )

        with open(history_path, "a", newline="", encoding="utf-8") as f:
            csv.writer(f).writerow(
                [
                    epoch + 1,
                    f"{lr:.8f}",
                    f"{train_metrics['loss']:.6f}",
                    f"{train_metrics['top1']:.6f}",
                    f"{train_metrics['macro_f1']:.6f}",
                    f"{val_metrics['loss']:.6f}",
                    f"{val_metrics['top1']:.6f}",
                    f"{val_metrics['top3']:.6f}",
                    f"{val_metrics['macro_f1']:.6f}",
                ]
            )

        for name, value in val_metrics.items():
            writer.add_scalar(f"val/{name}", value, epoch + 1)
        writer.add_scalar("train/loss", train_metrics["loss"], epoch + 1)
        writer.add_scalar("train/top1", train_metrics["top1"], epoch + 1)
        writer.add_scalar("lr", lr, epoch + 1)

        checkpoint = {
            "model_state": model.state_dict(),
            "class_names": class_names,
            "backbone": args.backbone,
            "image_size": args.image_size,
            "epoch": epoch + 1,
            "val_metrics": val_metrics,
        }
        torch.save(checkpoint, output_dir / "last.pt")
        if val_metrics["macro_f1"] > best_f1:
            best_f1 = val_metrics["macro_f1"]
            torch.save(checkpoint, output_dir / "best.pt")

    writer.close()
    print(f"best val macro_f1={best_f1:.4f}  checkpoint={output_dir / 'best.pt'}")


if __name__ == "__main__":
    main()