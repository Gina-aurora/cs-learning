"""FastAPI inference service."""

from __future__ import annotations

import io
import os
from contextlib import asynccontextmanager
from pathlib import Path

from fastapi import FastAPI, File, HTTPException, UploadFile
from fastapi.responses import FileResponse
from PIL import Image

from src.infer import load_bundle, predict_pil

CHECKPOINT = Path(os.getenv("MODEL_PATH", "outputs/resnet18/best.pt"))
STATIC_DIR = Path(__file__).resolve().parent / "static"
ALLOWED_TYPES = {"image/jpeg", "image/png", "image/webp"}


@asynccontextmanager
async def lifespan(app: FastAPI):
    if not CHECKPOINT.exists():
        raise RuntimeError(
            f"Checkpoint not found: {CHECKPOINT}. Train a model or set MODEL_PATH."
        )
    app.state.model, app.state.class_names, app.state.transform, app.state.device = (
        load_bundle(CHECKPOINT)
    )
    yield


app = FastAPI(title="Pet Breed Classifier", version="0.1.0", lifespan=lifespan)


@app.get("/", include_in_schema=False)
def index() -> FileResponse:
    return FileResponse(STATIC_DIR / "index.html")


@app.get("/health")
def health() -> dict:
    return {"status": "ok", "num_classes": len(app.state.class_names)}


@app.post("/predict")
async def predict(file: UploadFile = File(...), topk: int = 3) -> dict:  # noqa: B008
    if file.content_type not in ALLOWED_TYPES:
        raise HTTPException(
            status_code=400, detail=f"Unsupported content type: {file.content_type}"
        )

    data = await file.read()
    if not data:
        raise HTTPException(status_code=400, detail="Empty file")

    try:
        image = Image.open(io.BytesIO(data))
        image.load()
    except Exception as exc:
        raise HTTPException(status_code=400, detail="Invalid image file") from exc

    predictions = predict_pil(
        app.state.model,
        app.state.class_names,
        app.state.transform,
        image,
        app.state.device,
        topk=topk,
    )
    return {"predictions": predictions}