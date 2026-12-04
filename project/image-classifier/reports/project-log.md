# 项目开发日志

## 2026-12-04

- 搭建项目骨架、数据加载、训练/评估/推理代码。
- 安装 PyTorch 2.15.0+cpu、torchvision 0.29.2。
- 通过 `pytest`（3 项）与 `ruff` 检查。
- 新增 TTA 评估、Grad-CAM、FastAPI Web 上传界面、Dockerfile。
- 开始下载 Oxford-IIIT Pet（约 792 MB）。

## 待办

- [ ] 下载完成后检查数据划分与标签范围
- [ ] 跑 CPU 基线（冻结 backbone + 分类头）
- [ ] 记录验证集/测试集指标
- [ ] 用 Grad-CAM 做一次错误分析
- [ ] 补充 README 结果表

## 环境备注

- 本机无 NVIDIA GPU，训练使用 CPU；正式实验建议放到云 GPU。
- GitHub 直连不稳定，Git 已配置本地代理 `127.0.0.1:7890`。