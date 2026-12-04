"""Quick sanity check for the downloaded Oxford-IIIT Pet dataset."""

from collections import Counter

from torchvision.datasets import OxfordIIITPet


def main() -> None:
    for split in ("trainval", "test"):
        dataset = OxfordIIITPet(root="data", split=split, download=False)
        labels = getattr(dataset, "_labels", [])
        first_label = int(dataset[0][1])
        print(
            f"{split}: {len(dataset)} images, {len(dataset.classes)} classes, "
            f"first label={first_label}, "
            f"label range=({min(labels)}, {max(labels)})"
        )
        print("  per-class counts (min/max):", end=" ")
        counts = Counter(labels)
        print(f"{min(counts.values())} / {max(counts.values())}")


if __name__ == "__main__":
    main()