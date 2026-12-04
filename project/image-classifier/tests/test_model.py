import torch
from PIL import Image

from src.data.dataset import build_transforms
from src.explain import compute_gradcam
from src.models.build import build_model


def test_model_output_shape():
    model = build_model("resnet18", num_classes=37, pretrained=False)
    model.eval()
    with torch.inference_mode():
        output = model(torch.randn(2, 3, 224, 224))
    assert output.shape == (2, 37)


def test_eval_transform_shape():
    transform = build_transforms(224, train=False)
    output = transform(Image.new("RGB", (320, 240)))
    assert output.shape == (3, 224, 224)


def test_strong_transform_shape():
    transform = build_transforms(224, train=True, strong=True)
    output = transform(Image.new("RGB", (320, 240)))
    assert output.shape == (3, 224, 224)


def test_gradcam_shape():
    model = build_model("resnet18", num_classes=37, pretrained=False)
    model.eval()
    cam, class_index, probability = compute_gradcam(model, torch.randn(1, 3, 224, 224))
    assert cam.ndim == 2
    assert 0 <= class_index < 37
    assert 0.0 <= probability <= 1.0