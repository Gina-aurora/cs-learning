"""Model construction helpers."""

from __future__ import annotations

from torch import nn
from torchvision import models


def build_model(backbone: str = "resnet18", num_classes: int = 37, pretrained: bool = True):
    """Build a torchvision classifier with a new classification head."""
    weights = "IMAGENET1K_V1" if pretrained else None
    try:
        model = models.get_model(backbone, weights=weights)
    except ValueError as exc:
        raise ValueError(f"Unsupported backbone: {backbone}") from exc

    if hasattr(model, "fc") and isinstance(model.fc, nn.Linear):
        model.fc = nn.Linear(model.fc.in_features, num_classes)
    elif hasattr(model, "classifier") and isinstance(model.classifier, nn.Sequential):
        last = model.classifier[-1]
        if not isinstance(last, nn.Linear):
            raise ValueError(f"Cannot replace classifier head of {backbone}")
        model.classifier[-1] = nn.Linear(last.in_features, num_classes)
    else:
        raise ValueError(f"Cannot find a linear head in {backbone}")

    return model