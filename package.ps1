$ErrorActionPreference='Stop'
$files='AiPinyin.dll','Profile.exe','lexicon.tsv','Install.cmd','Update.cmd','Uninstall.cmd','Cloud-On.cmd','Cloud-Off.cmd','Setup.ps1','使用说明.md','Notices'
$items=@($files|ForEach-Object {Join-Path (Join-Path $PSScriptRoot dist) $_})
$zip=Join-Path $PSScriptRoot 'AI-Pinyin-Windows-x64-0.4.zip'
Compress-Archive -LiteralPath $items -DestinationPath $zip -Force
Get-FileHash -LiteralPath $zip -Algorithm SHA256
