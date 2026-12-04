# Week 02 学习记录

日期：2026-12-08 ～（按实际填写）

## 本周目标

- [ ] 能在终端定位文件，区分当前目录、相对路径、绝对路径
- [ ] 能用 `git status` / `git diff` / `git log` 查看状态、差异和历史
- [ ] 能创建分支、提交修改、合并回 `main`
- [ ] 能关联远程仓库并完成 `push` / `pull`
- [ ] 能在项目里创建并使用 Python 虚拟环境
- [ ] 完成命令行小程序 `study_log.py`，处理正常与非法输入

## 环境

- 项目虚拟环境：`E:\Gina\study\cs-learning\.venv`
- 解释器：`E:\Gina\study\cs-learning\.venv\Scripts\python.exe`
- 激活（Git Bash）：`source .venv/Scripts/activate`
- 激活（PowerShell）：`.\.venv\Scripts\Activate.ps1`

## 周一：终端路径与文件管理

执行的命令：

```bash
pwd
ls -la
cd ~
mkdir week02-practice
cd week02-practice
touch notes.txt
```

观察与结论：

- 当前目录：
- 绝对路径与相对路径的区别：
- 遇到的问题：

## 周二：Git 状态、差异与历史

```bash
git status
git diff
git add README.md
git diff --staged
git commit -m "docs: add week 02 goals"
git log --oneline -5
```

三个区域的理解：

- 工作区：
- 暂存区：
- 提交记录：

## 周三：分支与合并

```bash
git switch -c week02-notes
# 编辑 notes/week02.md
git add notes/week02.md
git commit -m "docs: add week 02 notes"
git switch main
git merge week02-notes
git log --oneline --graph --all
```

结论：

- 分支是什么：
- 为什么先切分支再改：
- 合并结果（fast-forward / merge commit）：

## 周四：远程仓库

```bash
git remote -v
git branch
git push -u origin main
git pull
```

结果：

- origin 地址：`https://github.com/Gina-aurora/cs-learning.git`
- 本次推送的提交：
- GitHub 网页是否出现：

### 认证/网络问题记录

- 完整报错：
- 排查过程：
- 最终解决：

## 周五：Python 虚拟环境

```bash
python -m venv .venv
source .venv/Scripts/activate
python --version
python -m pip --version
deactivate
```

结论：

- 虚拟环境的作用：
- 为什么不能把 `.venv/` 提交进 Git：
- PyCharm 中确认的解释器路径：

## 周六：小项目 study_log.py

程序位置：`project/`（按实际填写）

测试记录：

| 输入 | 预期 | 实际 |
|---|---|---|
| 主题「Git 分支」，时长 1.5 | 正常输出记录 | |
| 主题为空 | 提示不能为空 | |
| 时长输入 abc | 提示输入数字 | |
| 时长输入 -1 | 提示不能为负 | |

## 周日：复盘与自测

- [ ] 能解释 `pwd`、`cd`、`ls` 的作用
- [ ] 提交前会用 `git diff` 检查改动
- [ ] 能查看提交历史并说明一次提交改了什么
- [ ] 能创建、切换、合并分支
- [ ] 能用 `git remote -v` 检查远程地址
- [ ] 能运行 `.venv` 中的 Python
- [ ] `study_log.py` 通过三类测试

## 问题与排查

### 问题 1

- 现象：
- 原因：
- 解决：

### 问题 2

- 现象：
- 原因：
- 解决：

## 下周重点

-