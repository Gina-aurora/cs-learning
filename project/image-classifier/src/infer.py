"""Single-image inference."""

from __future__ import annotations

import argparse
from pathlib import Path

import torch
from PIL import Image

from src.data.dataset import build_transforms
from src.models.build import build_model


def load_bundle(checkpoint_path: str | Path, device: torch.device | None = None):
    device = device or torch.device("cuda" if torch.cuda.is_available() else "cpu")
    checkpoint = torch.load(checkpoint_path, map_location=device, weights_only=False)

    class_names: list[str] = checkpoint["class_names"]
    model = build_model(checkpoint["backbone"], len(class_names), pretrained=False)
    model.load_state_dict(checkpoint["model_state"])
    model.to(device).eval()

    image_size = checkpoint.get("image_size", 224)
    transform = build_transforms(image_size, train=False)
    return model, class_names, transform, device


@torch.inference_mode()
def predict_pil(
    model,
    class_names: list[str],
    transform,
    image: Image.Image,
    device: torch.device,
    topk: int = 3,
) -> list[dict]:
    tensor = transform(image.convert("RGB")).unsqueeze(0).to(device)
    probabilities = model(tensor).softmax(dim=1)[0]
    k = min(topk, len(class_names))
    confidences, indices = probabilities.topk(k)
    return [
        {"class": class_names[int(index)], "confidence": round(float(confidence), 4)}
        for confidence, index in zip(confidences.cpu(), indices.cpu())
    ]


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Predict one image")
    parser.add_argument("--checkpoint", required=True)
    parser.add_argument("--image", required=True)
    parser.add_argument("--topk", type=int, default=3)
    return parser.parse_args()


def main() -> None:
    args = parse_args()
    model, class_names, transform, device = load_bundle(args.checkpoint)
    image = Image.open(args.image)
    for item in predict_pil(model, class_names, transform, image, device, args.topk):
        print(f"{item['class']:<20} {item['confidence']:.4f}")


if __name__ == "__main__":
    main()