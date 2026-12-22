# 实验记录

> 每次实验只改一个变量，记录配置、指标和结论。指标以测试集为准，调参只看验证集。

## 结果汇总

| 日期 | 实验 | 关键配置 | Val Top-1 | Val macro-F1 | Test Top-1 | Test macro-F1 | 结论 |
|---|---|---|---|---|---|---|---|
| 2026-12-19 | baseline | resnet18, freeze 3, 9/15 epochs | 0.9348 | 0.9351 | 0.8986 | 0.8977 | 可用基线；验证集与测试集相差约 3.6pp，存在一定过拟合 |
| 2026-12-19 | + TTA | hflip 平均 | — | — | 0.9000 | 0.8991 | TTA 小幅提升（Top-1 +0.14pp，F1 +0.14pp），无训练成本 |
| 2026-12-22 | + stronger aug | RandAugment + RandomErasing + Mixup 0.2, 9 epochs | 0.9223 | 0.9221 | 0.8899 | 0.8878 | 同轮数下未超过基线：强增强显著减慢收敛（train top1 42% vs 98%），需要更长训练 |
| 2026-12-22 | + stronger aug + TTA | 同上 + hflip 平均 | — | — | 0.8945 | 0.8923 | TTA 带来 +0.56pp，但仍低于基线+TTA（0.90/0.8991） |
| 2026-12-22 | backbone: resnet50 | 3/9 epochs（内存终止，best 在 epoch 2，仅冻结头） | 0.9312 | 0.9311 | 0.9052 | 0.9017 | 仅冻结阶段就超过 ResNet18 基线；完整微调预期更高 |
| 2026-12-22 | resnet50 + TTA | hflip 平均 | — | — | 0.9087 | 0.9055 | TTA +0.35pp |
| 2026-12-22 | backbone: efficientnet_b0 | 9 epochs，完整训练 | 0.9257 | 0.9265 | 0.9024 | 0.9004 | 同预算下略优于 ResNet18（+0.38pp Top-1）；训练指标更低说明正则更强 |
| 2026-12-22 | efficientnet_b0 + TTA | hflip 平均 | — | — | 0.8997 | 0.8978 | TTA 在 EfficientNet 上反而略降 Top-1/F1（Top-3 略升），说明翻转敏感性不同于 ResNet |

### EfficientNet-B0 backbone 对比（2026-12-22）

- 日期：2026-12-22
- 目的：用更轻量的 backbone 完成完整 9 轮对比
- 改动：backbone 从 resnet18 换成 efficientnet_b0，其余配置相同
- 结果：
  - 训练完整 9 轮，best.pt 为 epoch 7（val macro-F1 0.9265）
  - Val Top-1：0.9257
  - Test Top-1：0.9024
  - Test Top-3：0.9853
  - Test macro-F1：0.9004
  - +TTA：Test Top-1 0.8997（-0.27pp）/ macro-F1 0.8978（-0.26pp）/ Top-3 0.9866（+0.13pp）
- 结论：EfficientNet-B0 在同等训练预算下优于 ResNet18；但 hflip TTA 对它略有负作用，TTA 不是无条件增益
- 下一步：三个 backbone 汇总见下表

### Backbone 汇总（同 9 轮预算，CPU）

| backbone | 轮次 | Test Top-1 | Test macro-F1 | 备注 |
|---|---|---|---|---|
| resnet18 | 9 | 0.8986 | 0.8977 | 基线 |
| resnet50 | 3（内存终止） | 0.9052 | 0.9017 | 仅冻结头阶段，仍有提升空间 |
| efficientnet_b0 | 9（完整） | 0.9024 | 0.9004 | 完整训练下最稳的对比点 |

### ResNet50 backbone 对比（2026-12-22，部分轮次）

- 日期：2026-12-22
- 目的：对比更强 backbone 在相同数据与预算下的表现
- 改动：backbone 从 resnet18 换成 resnet50，其余配置相同（9 轮计划）
- 结果：
  - 训练到第 3 轮（冻结阶段结束）时被系统内存保护机制终止，best.pt 为 epoch 2（val macro-F1 0.9311）
  - Val Top-1：0.9312
  - Test Top-1：0.9052
  - Test Top-3：0.9883
  - Test macro-F1：0.9017
  - +TTA：Test Top-1 0.9087 / macro-F1 0.9055
- 结论：ResNet50 仅用 2 轮冻结训练就超过 ResNet18 训练 9 轮的结果（+0.66pp Top-1），backbone 容量是当前瓶颈之一；若完成全量微调预计还能提升
- 下一步：释放内存后补跑完整 9 轮（或 6 轮）ResNet50；再决定是否用 EfficientNet-B0 补充对比

### 强增强 + Mixup（2026-12-22）

- 日期：2026-12-22
- 目的：验证 RandAugment / RandomErasing / Mixup 对泛化的帮助
- 改动：训练增强加入 RandAugment(num_ops=2, magnitude=9)、RandomErasing(p=0.25)、Mixup(alpha=0.2)
- 配置：resnet18, freeze 3, epochs 9, batch 32, lr 3e-4, image 224（其余同基线）
- 结果：
  - Val Top-1：0.9221（best，epoch 8/9）
  - Val macro-F1：0.9223
  - Test Top-1：0.8899
  - Test Top-3：0.9796
  - Test macro-F1：0.8878
  - +TTA：Test Top-1 0.8945 / macro-F1 0.8923
- 结论：9 轮内强增强未收敛（train top1 仅 42%，Mixup 会压低训练指标），泛化收益被“训练不足”抵消；基线的轻增强在同等预算下更划算
- 下一步：若保留强增强，需要 15–20 轮或只启用 RandAugment（去掉 Mixup）再对比

### 基线（2026-12-19）

- 日期：2026-12-19
- 目的：建立第一组可复现基线指标
- 改动：无（首个实验）
- 配置：resnet18, freeze 3 epochs, 15 epochs 计划, batch 32, lr 3e-4, image 224, Cosine, label smoothing 0.1
- 结果：
  - 训练在第 9 轮被迫终止（系统内存不足），best.pt 为第 9 轮（按 val macro-F1 保存）
  - Val Top-1：0.9348（epoch 9）
  - Val macro-F1：0.9351
  - Test Top-1：0.8986
  - Test Top-3：0.9793
  - Test macro-F1：0.8977
- 结论：迁移学习迁移效果良好；train Top-1 已达 98%，val/test 更低，说明继续训练需加正则或早停
- 下一步：待内存恢复后补跑剩余轮次或改用更强数据增强

### 基线 + TTA（2026-12-19）

- 日期：2026-12-19
- 目的：验证水平翻转 TTA 的收益
- 改动：推理时原图 + 水平翻转平均
- 结果：
  - Test Top-1：0.9000（+0.0014）
  - Test Top-3：0.9804（+0.0011）
  - Test macro-F1：0.8991（+0.0014）
- 结论：稳赚不赔的推理侧增益，保留；与增强策略改动互不冲突

## 实验模板

### 实验名称

- 日期：
- 目的：
- 改动（只写一个变量）：
- 配置：
- 结果：
  - Val Top-1：
  - Val macro-F1：
  - Test Top-1：
  - Test Top-3：
  - Test macro-F1：
- 结论：
- 下一步：

## 错误分析记录

| 易混类别 A | 易混类别 B | 样本数 | 典型原因（模糊/遮挡/背景/标签） | 处理方式 |
|---|---|---|---|---|
| American Pit Bull Terrier | Staffordshire Bull Terrier | 最多的一对（约 40/100 被误判） | 同为斗牛犬类型：短毛、白色斑块、肌肉体型和头型高度相似；拍摄角度和姿势差异大 | 加针对性的强增强（RandAugment）；查看 Grad-CAM 是否只关注头部；考虑更高分辨率 |
| Staffordshire Bull Terrier | American Pit Bull Terrier / American Bulldog | 约 30/89 + 部分误判到 Bulldog | 同上，三种斗牛犬在幼年/侧脸照片上几乎难分 | 同左；可先合并混淆簇分析，再细分 |
| Abyssinian | Bengal | 约 10/98 | 修长体型与花纹（ticked tabby）接近，照片背景复杂时更明显 | 强增强 + 更强 backbone |
| Ragdoll / Maine Coon / Birman | 互相混淆 | 各约 10–20/100 | 长毛猫品种，毛色分布和体型相近；部分照片只拍到头部或躺姿 | 更高分辨率 + 裁剪增强 |
| 整体 | — | 3669 张中约 372 张 Top-1 错误 | 训练 9 轮后 train Top-1 98% vs test 89.9%，存在过拟合 | 补完训练轮次、加正则/早停、增强策略对比 |