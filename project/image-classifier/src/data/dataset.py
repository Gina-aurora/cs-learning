"""Oxford-IIIT Pet dataset and dataloaders.

Some torchvision versions return 1-based labels for this dataset, others
0-based. All datasets produced here are remapped to 0..36 so they work with
CrossEntropyLoss.
"""

from __future__ import annotations

from pathlib import Path

from sklearn.model_selection import train_test_split
from torch.utils.data import DataLoader, Dataset, Subset
from torchvision import datasets, transforms

IMAGENET_MEAN = (0.485, 0.456, 0.406)
IMAGENET_STD = (0.229, 0.224, 0.225)


def build_transforms(
    image_size: int = 224, train: bool = True, strong: bool = False
) -> transforms.Compose:
    if train:
        operations = [
            transforms.RandomResizedCrop(image_size, scale=(0.65, 1.0)),
            transforms.RandomHorizontalFlip(),
        ]
        if strong:
            operations.append(transforms.RandAugment(num_ops=2, magnitude=9))
        operations.append(
            transforms.ColorJitter(brightness=0.2, contrast=0.2, saturation=0.2)
        )
        operations.extend(
            [
                transforms.ToTensor(),
                transforms.Normalize(IMAGENET_MEAN, IMAGENET_STD),
            ]
        )
        if strong:
            operations.append(transforms.RandomErasing(p=0.25))
        return transforms.Compose(operations)

    resize_size = round(image_size * 256 / 224)
    return transforms.Compose(
        [
            transforms.Resize(resize_size),
            transforms.CenterCrop(image_size),
            transforms.ToTensor(),
            transforms.Normalize(IMAGENET_MEAN, IMAGENET_STD),
        ]
    )


class _TransformDataset(Dataset):
    """Apply a transform and remap labels to 0-based."""

    def __init__(
        self, base: Dataset, transform: transforms.Compose, label_offset: int = 0
    ) -> None:
        self.base = base
        self.transform = transform
        self.label_offset = label_offset

    def __len__(self) -> int:
        return len(self.base)

    def __getitem__(self, index: int):
        image, label = self.base[index]
        return self.transform(image), int(label) - self.label_offset


def _labels_of(base: Dataset) -> list[int]:
    labels = getattr(base, "_labels", None)
    if labels is None:
        labels = [base[i][1] for i in range(len(base))]
    return [int(label) for label in labels]


def _label_offset(base: Dataset) -> int:
    """torchvision versions differ on whether labels are 0- or 1-based."""
    return 1 if int(base[0][1]) >= 1 else 0


def build_datasets(
    data_dir: str | Path = "data",
    image_size: int = 224,
    val_ratio: float = 0.15,
    seed: int = 42,
    strong_aug: bool = False,
):
    """Return (train, val, test, class_names).

    The official trainval split is stratified into train/val. The official
    test split is never used for model selection.
    """
    data_dir = Path(data_dir)
    trainval = datasets.OxfordIIITPet(
        root=str(data_dir), split="trainval", download=True, transform=None
    )
    test_base = datasets.OxfordIIITPet(
        root=str(data_dir), split="test", download=True, transform=None
    )

    label_offset = _label_offset(trainval)
    targets = _labels_of(trainval)
    indices = list(range(len(trainval)))
    train_idx, val_idx = train_test_split(
        indices,
        test_size=val_ratio,
        stratify=targets,
        random_state=seed,
    )

    train_ds = Subset(
        _TransformDataset(
            trainval,
            build_transforms(image_size, train=True, strong=strong_aug),
            label_offset,
        ),
        train_idx,
    )
    val_ds = Subset(
        _TransformDataset(
            trainval, build_transforms(image_size, train=False), label_offset
        ),
        val_idx,
    )
    test_ds = _TransformDataset(
        test_base, build_transforms(image_size, train=False), label_offset
    )

    return train_ds, val_ds, test_ds, list(trainval.classes)


def build_loaders(
    data_dir: str | Path = "data",
    image_size: int = 224,
    val_ratio: float = 0.15,
    batch_size: int = 32,
    num_workers: int = 0,
    seed: int = 42,
    pin_memory: bool = False,
    strong_aug: bool = False,
):
    train_ds, val_ds, test_ds, class_names = build_datasets(
        data_dir=data_dir,
        image_size=image_size,
        val_ratio=val_ratio,
        seed=seed,
        strong_aug=strong_aug,
    )

    common = {
        "batch_size": batch_size,
        "num_workers": num_workers,
        "pin_memory": pin_memory,
    }
    train_loader = DataLoader(train_ds, shuffle=True, **common)
    val_loader = DataLoader(val_ds, shuffle=False, **common)
    test_loader = DataLoader(test_ds, shuffle=False, **common)

    return train_loader, val_loader, test_loader, class_names