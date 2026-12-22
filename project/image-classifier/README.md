# 宠物品种细粒度图像分类（PyTorch）

基于 Oxford-IIIT Pet 数据集的 37 类猫狗品种分类项目，用来练习完整的深度学习工程链路：数据处理、迁移学习、评估分析、推理服务与部署。

## 当前状态

- [x] 项目骨架与依赖
- [x] 数据加载、分层划分、数据增强
- [x] ResNet 迁移学习训练脚本
- [x] 测试集评估（Top-1 / Top-3 / macro-F1 / 混淆矩阵）
- [x] TTA 评估（水平翻转）
- [x] FastAPI 推理接口
- [x] Grad-CAM 可视化
- [x] Docker 部署与 GitHub Actions CI
- [x] 基线训练与测试集评估（2026-12-19）
- [ ] 改进实验（RandAugment / Mixup）

## 实验结果（2026-12-19，ResNet18，CPU）

训练 9/15 轮（因内存压力提前终止，best.pt 按 val macro-F1 保存于第 9 轮）：

| 评估 | Test Top-1 | Test Top-3 | Test macro-F1 |
|---|---:|---:|---:|
| 基线（best.pt） | 89.86% | 97.93% | 89.77% |
| + TTA（hflip） | **90.00%** | **98.04%** | **89.91%** |
| 强增强 + Mixup | 88.99% | 97.96% | 88.78% |
| 强增强 + Mixup + TTA | 89.45% | 97.96% | 89.23% |
| ResNet50（3 轮，冻结头） | 90.52% | 98.83% | 90.17% |
| ResNet50 + TTA | **90.87%** | **98.94%** | **90.55%** |
| EfficientNet-B0（9 轮完整） | 90.24% | 98.53% | 90.04% |
| EfficientNet-B0 + TTA | 89.97% | 98.66% | 89.78% |

强增强在 9 轮内未收敛（train top1 42% vs 基线 98%），同预算下未超过基线；结论与后续方向见 `reports/experiment-log.md`。

验证集第 9 轮：Top-1 93.48%、macro-F1 93.51%。主要错误集中在斗牛犬类（Pit Bull ↔ Staffordshire ↔ Bulldog）和长毛猫类（Ragdoll/Birman/Maine Coon），详见 `reports/experiment-log.md` 与混淆矩阵。

Grad-CAM 示例：`reports/gradcam_example1.png`（Abyssinian）、`reports/gradcam_example2.png`（American Bulldog），注意力集中在宠物本体，未明显依赖背景。

## 目录结构

```text
image-classifier/
├─ configs/           # 训练配置
├─ src/
│  ├─ data/           # 数据集与 DataLoader
│  ├─ models/         # 模型构建
│  ├─ train.py        # 训练入口
│  ├─ evaluate.py     # 测试集评估
│  └─ infer.py        # 单张推理
├─ app/main.py        # FastAPI 服务
├─ tests/             # pytest
├─ scripts/           # 数据下载等辅助脚本
├─ reports/           # 实验记录与图表
└─ requirements.txt
```

## 环境

项目共用 `cs-learning` 根目录的虚拟环境。先回到仓库根目录激活：

```bash
# Git Bash
source .venv/Scripts/activate

# PowerShell
.\.venv\Scripts\Activate.ps1
```

然后进入项目目录：

```bash
cd project/image-classifier
```

安装依赖（`.venv` 中已安装可跳过）：

```bash
pip install -r requirements.txt
```

## 数据

首次训练会自动下载 Oxford-IIIT Pet（约 800 MB）到 `data/`。也可以先手动下载并检查：

```bash
python scripts/download_data.py
```

划分方式：官方 `trainval` 按类别分层拆成 train/val = 85/15，官方 `test` 作为测试集。

## 训练

```bash
python -m src.train --config configs/resnet18.yaml
```

常用参数（命令行会覆盖 YAML）：

```bash
python -m src.train \
  --config configs/resnet18.yaml \
  --epochs 10 \
  --freeze-epochs 3 \
  --batch-size 32 \
  --lr 0.0003

# 强增强 + Mixup
python -m src.train --config configs/resnet18.yaml --strong-aug --mixup-alpha 0.2
```

说明：

- `freeze-epochs`：前 N 轮只训练分类头，之后解冻 backbone 全量微调。
- `--strong-aug`：加入 RandAugment 和 RandomErasing。
- `--mixup-alpha`：大于 0 时启用 Mixup（例如 0.2）。
- CPU 上训练较慢，建议先用较小 `image-size` 或冻结训练；有 GPU 时再跑完整实验。
- 输出：`outputs/<backbone>/best.pt`、`last.pt`、`history.csv`、`classes.json`，TensorBoard 日志在 `outputs/<backbone>/tb/`。

查看训练曲线：

```bash
tensorboard --logdir outputs
```

## 评估

```bash
python -m src.evaluate --checkpoint outputs/resnet18/best.pt
python -m src.evaluate --checkpoint outputs/resnet18/best.pt --tta
```

输出：`reports/test_metrics.json`、`reports/classification_report.txt`、`reports/confusion_matrix.png`。

## Grad-CAM

```bash
python -m src.explain \
  --checkpoint outputs/resnet18/best.pt \
  --image path/to/pet.jpg \
  --output reports/gradcam.png
```

输出原图与 Grad-CAM 热力图的对比，用于检查模型关注的是宠物本身还是背景。

## 单张推理

```bash
python -m src.infer --checkpoint outputs/resnet18/best.pt --image path/to/pet.jpg --topk 3
```

## 推理 API

```bash
uvicorn app.main:app --reload
```

浏览器打开 http://127.0.0.1:8000/ 可直接上传图片查看 Top-3；也可以调用接口：

```bash
curl -X POST http://127.0.0.1:8000/predict -F "file=@path/to/pet.jpg"
```

返回 Top-3 类别与置信度。模型路径可用环境变量 `MODEL_PATH` 指定。

## 演示步骤（验收）

```bash
# 1. 启动服务（默认 outputs/resnet18/best.pt，可换任一轮次）
MODEL_PATH=outputs/efficientnet_b0/best.pt python -m uvicorn app.main:app

# 2. 浏览器打开 http://127.0.0.1:8000/ 上传图片

# 3. 或命令行调用
curl -X POST http://127.0.0.1:8000/predict -F "file=@data/oxford-iiit-pet/images/Abyssinian_201.jpg"
```

已实测：`/health` 返回 `{"status":"ok","num_classes":37}`；`/predict` 返回 Top-3 类别与置信度。

复现实验命令：

```bash
# 基线
python -m src.train --config configs/resnet18.yaml
# 强增强 + Mixup
python -m src.train --config configs/resnet18.yaml --strong-aug --mixup-alpha 0.2
# backbone 对比
python -m src.train --config configs/resnet18.yaml --backbone efficientnet_b0 --output-dir outputs/efficientnet_b0
# 评估（可加 --tta）
python -m src.evaluate --checkpoint outputs/efficientnet_b0/best.pt --tta
```

## Docker

```bash
docker build -t pet-classifier .
docker run --rm -p 8000:8000 -v "$PWD/outputs:/app/outputs" pet-classifier
```

训练产物 `outputs/` 不打进镜像，运行时挂载进去。

## 测试

```bash
pytest
```

## 实验记录

每次实验的配置、指标和结论记录在 `reports/experiment-log.md`。

## 实现说明

- torchvision 的 Oxford-IIIT Pet 标签是 **1-based**（1–37），本项目在数据层统一转成 0-based。
- 指标以 **macro-F1** 为主，避免只看 accuracy。
- `.venv/`、`data/`、`outputs/`、`*.pth` 已在 `.gitignore` 中忽略。