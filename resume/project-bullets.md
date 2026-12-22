# 项目描述（简历用）

## 宠物品种细粒度图像分类（PyTorch）

- 基于 Oxford-IIIT Pet 37 类数据集与 torchvision 迁移学习，实现 ResNet18 / ResNet50 / EfficientNet-B0 三种 backbone 的训练、评估与推理完整链路；CPU 环境下完整训练模型测试集 **Top-1 90.2%、Top-3 98.5%**（macro-F1 90.0%）。
- 设计并执行消融实验：对比 RandAugment + Mixup 与基线（同 9 轮预算下 -0.87pp，定位为收敛速度问题），评估 hflip TTA 增益（ResNet18 +0.14pp、ResNet50 +0.35pp、EfficientNet-B0 -0.27pp），结合混淆矩阵与 Grad-CAM 分析易混类别（Pit Bull ↔ Staffordshire，Pit Bull recall 仅 47%）。
- 交付可演示工程：FastAPI 推理服务（`/health`、`/predict`、浏览器上传页）、Dockerfile、GitHub Actions CI（ruff + pytest），并通过本地 API 冒烟测试验证端到端预测链路。

> 数字来源：`project/image-classifier/reports/experiment-log.md`（2026-12-19 ～ 2026-12-22）。