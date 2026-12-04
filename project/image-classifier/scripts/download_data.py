"""Download the Oxford-IIIT Pet dataset into data/."""

from torchvision.datasets import OxfordIIITPet


def main() -> None:
    for split in ("trainval", "test"):
        dataset = OxfordIIITPet(root="data", split=split, download=True)
        print(f"{split}: {len(dataset)} images, {len(dataset.classes)} classes")


if __name__ == "__main__":
    main()