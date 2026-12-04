# 实验记录

> 每次实验只改一个变量，记录配置、指标和结论。指标以测试集为准，调参只看验证集。

## 结果汇总

| 日期 | 实验 | 关键配置 | Val Top-1 | Val macro-F1 | Test Top-1 | Test macro-F1 | 结论 |
|---|---|---|---|---|---|---|---|
| | baseline | resnet18, freeze 3, 15 epochs | | | | | |
| | + stronger aug | RandAugment / Mixup | | | | | |
| | + TTA | hflip | | | | | |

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
| | | | | |