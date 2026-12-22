# Week 04 学习记录

日期：2026-12-15 ～ 2026-12-22

## 本周目标（对照《学习计划-2026-12》第 4 周）

- [x] 数据增强对比：基础增强 vs RandAugment + Mixup
- [x] TTA 前后指标对比
- [x] 至少 2 个 backbone 对比（ResNet18 / ResNet50 / EfficientNet-B0）
- [x] 错误分析：易混类别、原因
- [ ] Docker 构建并运行成功（本机未安装 Docker，待补）
- [x] GitHub Actions CI
- [x] 写 3 条简历 bullet（`resume/project-bullets.md`）
- [x] 整理演示步骤（项目 README「演示步骤」）

## 实验结果速览

| 实验 | Test Top-1 | Test macro-F1 | 结论 |
|---|---:|---:|---|
| ResNet18 基线（9 轮） | 89.86% | 89.77% | 可用基线 |
| + TTA | 90.00% | 89.91% | 小幅稳定增益 |
| 强增强 + Mixup（9 轮） | 88.99% | 88.78% | 同预算未收敛，负收益 |
| ResNet50（3 轮，内存终止） | 90.52% | 90.17% | 部分训练即超基线 |
| ResNet50 + TTA | 90.87% | 90.55% | 当前最好（部分训练） |
| EfficientNet-B0（9 轮完整） | 90.24% | 90.04% | 完整训练下最稳的对比点 |
| EfficientNet-B0 + TTA | 89.97% | 89.78% | TTA 对它有负作用 |

完整记录：`project/image-classifier/reports/experiment-log.md`。

## 做了什么

1. 修复数据集问题：本地 images.tar.gz 不完整（432MB/792MB），重新下载并通过 MD5 校验；补下载 annotations。
2. 修复预训练权重：torch.hub 下载的 resnet18 权重哈希不符，手动下载并 SHA256 校验；后续对 resnet50、efficientnet_b0 权重先下载校验再训练。
3. 完成基线训练 9/15 轮（系统内存不足被终止），评估 + TTA，生成 2 张 Grad-CAM。
4. 完成强增强、ResNet50、EfficientNet-B0 三组对比实验与评估。
5. FastAPI 服务冒烟测试：`/health` 正常，`/predict` 返回 Top-3 且分类正确。
6. CI 上 GitHub（`cs-learning/.github/workflows/ci.yml`），push 后自动跑 ruff + pytest，两次均通过。
7. 更新实验记录、README 结果表，产出简历 bullet 与演示步骤。

## 问题与经验

### 训练被系统终止（内存不足）

- 现象：后台训练进程被「系统内存不足」保护机制杀掉，exit code 非 0，但 `history.csv` 与 `best.pt` 保留已完成轮次。
- 经验：长训练前关闭微信/QQ/钉钉/多余编辑器；可用 `CLAUDE_CODE_DISABLE_BG_SHELL_PRESSURE_REAP=1` 关闭后台回收（启动 Claude Code 时设置）。
- 影响：ResNet50 只完成 3 轮，已记录为「部分轮次」，结论中注明。

### 预训练权重哈希校验失败

- 现象：`RuntimeError: invalid hash value`，下载内容损坏。
- 解决：curl 重新下载到 `~/.cache/torch/hub/checkpoints/`，`sha256sum` 校验前缀与文件名一致后再训练。

### TTA 不是无条件增益

- ResNet18 +0.14pp、ResNet50 +0.35pp，但 EfficientNet-B0 -0.27pp。
- 结论：TTA 的效果依赖模型对翻转的敏感性，需要实测而不是默认开启。

### 本机无 Docker

- `docker` 命令不存在，容器构建验证待安装 Docker Desktop 后补做。

## 下周（第 5 周）计划

- C++ 主语言：STL、RAII、智能指针、CMake
- 任务管理器 v1：增删改查 + 文件持久化 + 异常处理 + 至少 5 个测试
- 数据结构：线性表、栈、队列；Hot 100 完成 15–20 道
- 操作系统课：程序与内存部分笔记
- 补：Docker 验证（如安装）、可选补跑 ResNet50 完整轮次