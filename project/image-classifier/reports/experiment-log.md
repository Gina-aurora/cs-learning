# 实验记录

> 每次实验只改一个变量，记录配置、指标和结论。指标以测试集为准，调参只看验证集。

## 结果汇总

| 日期 | 实验 | 关键配置 | Val Top-1 | Val macro-F1 | Test Top-1 | Test macro-F1 | 结论 |
|---|---|---|---|---|---|---|---|
| 2026-12-19 | baseline | resnet18, freeze 3, 9/15 epochs | 0.9348 | 0.9351 | 0.8986 | 0.8977 | 可用基线；验证集与测试集相差约 3.6pp，存在一定过拟合 |
| 2026-12-19 | + TTA | hflip 平均 | — | — | 0.9000 | 0.8991 | TTA 小幅提升（Top-1 +0.14pp，F1 +0.14pp），无训练成本 |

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