import torch
from PIL import Image

from src.data.dataset import build_transforms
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