# CS Learning

面向开发实习的计算机学习仓库：记录每周学习笔记、练习代码与项目成果。

## 目录结构

```text
cs-learning/
├─ README.md
├─ notes/      # 每周学习笔记：学了什么、做了什么、遇到的问题与解决过程
├─ python/     # Python 练习
├─ cpp/        # C++ 练习
├─ project/    # 可运行的项目
└─ resume/     # 简历 LaTeX 源码与 PDF（后续）
```

## 环境

- OS：Windows 11
- 终端：Git Bash / PowerShell
- Python：3.12.4
- Git：2.55.0
- C++ 编译器：MinGW-w64 g++ 13.2.0

## 运行

### Python

```bash
python python/hello.py
```

### C++

```bash
g++ cpp/main.cpp -o cpp/main.exe
./cpp/main.exe
```

若本机尚未配置编译器，见 `notes/week01.md` 中的记录。

## 学习进度

- [x] Week 01：环境检查、终端基础、Git 入门（进行中）
- [ ] Week 02：Git 工作流、分支、远程仓库、虚拟环境
- [ ] 项目：基于 PyTorch 的图像分类

## 项目

- [宠物品种图像分类](project/image-classifier/README.md)：PyTorch 迁移学习，Oxford-IIIT Pet 37 类（骨架已完成）