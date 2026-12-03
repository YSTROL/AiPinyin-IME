# AI 拼音输入法（AiPinyin-IME）

Windows x64 拼音输入法原型。输入时实时预览中文，夹在拼音里的英文和数字可按原样保留。用 Tab 确认预览，用 Enter 保留本次原文，用 Esc 取消当前组合。

`zheciyanjiudejiyinbaokuoatf2hescpxdenggengduodexiangguanjiyin` → 这次研究的基因包括atf2和scpx等更多的相关基因。

## 安装与试用

从 [v0.4 发布页](https://github.com/YSTROL/AiPinyin-IME/releases/tag/v0.4) 下载 Windows x64 安装包。解压后可以用 `Profile.exe` 试用离线预览，首次安装运行 `Install.cmd`。已装 0.1 至 0.3 的用户运行 `Update.cmd`。默认使用本地词表，云端预测可选。安装、按键、云端配置和卸载见[使用说明](dist/使用说明.md)。

## 构建与测试

在仓库根目录使用 PowerShell 运行。构建依赖放在仓库的上一级，运行时无需 Python 或 Zig。

```powershell
python -m pip install --target ../ai-pinyin-build-tools --no-deps ziglang==0.14.1 nlohmann_json==3.12.0
python -m pip install --target ../ai-pinyin-build-tools/lexicon --no-deps jieba==0.42.1 pypinyin==0.55.0
python ./src/build_lexicon.py
./build.ps1 all
./build.ps1 probe
./dist/Profile.exe self-test
./package.ps1
```

`all` 构建输入法 DLL 和试用程序，并运行转换回归测试。`probe` 在独立的 Windows RichEdit 控件中验证逐键输入、预览和上屏。测试不会安装输入法或启用云端。输入法通过 Windows Text Services Framework 接入。

第三方许可声明在 [dist/Notices](dist/Notices)。
