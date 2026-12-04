"""Grad-CAM visualization for a trained checkpoint."""

from __future__ import annotations

import argparse
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import torch
import torch.nn.functional as F
from PIL import Image

from src.infer import load_bundle


def target_layer_of(model) -> torch.nn.Module:
    if hasattr(model, "layer4"):
        return model.layer4[-1]
    raise ValueError("Grad-CAM target layer is only defined for ResNet backbones")


def compute_gradcam(
    model: torch.nn.Module,
    tensor: torch.Tensor,
    class_index: int | None = None,
) -> tuple[np.ndarray, int, float]:
    activations: dict[str, torch.Tensor] = {}

    def hook(_module, _inputs, output):
        activations["value"] = output

    handle = target_layer_of(model).register_forward_hook(hook)
    try:
        logits = model(tensor)
        probabilities = logits.softmax(dim=1)[0]
        if class_index is None:
            class_index = int(probabilities.argmax())
        score = logits[0, class_index]
        gradients = torch.autograd.grad(score, activations["value"])[0]
    finally:
        handle.remove()

    weights = gradients.mean(dim=(2, 3), keepdim=True)
    cam = torch.relu((weights * activations["value"]).sum(dim=1))[0]
    cam = cam.detach().cpu().numpy()
    cam = (cam - cam.min()) / max(cam.max() - cam.min(), 1e-8)
    return cam, class_index, float(probabilities[class_index].detach())


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Visualize Grad-CAM for one image")
    parser.add_argument("--checkpoint", required=True)
    parser.add_argument("--image", required=True)
    parser.add_argument("--output", default="reports/gradcam.png")
    parser.add_argument("--class-index", type=int, default=None)
    return parser.parse_args()


def main() -> None:
    args = parse_args()
    model, class_names, transform, device = load_bundle(args.checkpoint)
    model.requires_grad_(True)

    image = Image.open(args.image).convert("RGB")
    tensor = transform(image).unsqueeze(0).to(device)
    cam, class_index, probability = compute_gradcam(model, tensor, args.class_index)

    size = tensor.shape[-1]
    cam_tensor = torch.from_numpy(cam)[None, None]
    cam = (
        F.interpolate(cam_tensor, size=(size, size), mode="bilinear", align_corners=False)[0, 0]
        .numpy()
    )
    shown = image.resize((size, size))

    fig, axes = plt.subplots(1, 2, figsize=(10, 4))
    axes[0].imshow(shown)
    axes[0].set_title("Input")
    axes[1].imshow(shown)
    axes[1].imshow(cam, cmap="jet", alpha=0.45)
    axes[1].set_title(f"Grad-CAM: {class_names[class_index]} ({probability:.2f})")
    for axis in axes:
        axis.axis("off")
    fig.tight_layout()

    output = Path(args.output)
    output.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(output, dpi=200)
    plt.close(fig)
    print(f"predicted: {class_names[class_index]} ({probability:.4f})")
    print(f"saved: {output}")


if __name__ == "__main__":
    main()