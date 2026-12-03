param([ValidateSet('Install','Update','Uninstall')] [string]$Action='Install')
#requires -RunAsAdministrator
$ErrorActionPreference='Stop'
if(-not [Environment]::Is64BitProcess){throw 'Use 64-bit PowerShell.'}
$dst=Join-Path $env:ProgramFiles 'AiPinyinPrototype'
$cls='HKLM:\Software\Classes\CLSID\{3EE36A61-B11E-4AC6-90D1-F9D0A0A7FC12}'
$server=Join-Path $cls InprocServer32
$files=@('AiPinyin.dll','lexicon.tsv','Profile.exe')
$new=Join-Path $dst '0.4'
$previous=@((Join-Path $dst '0.2'),(Join-Path $dst '0.3'))
$oldDll=Join-Path $dst 'AiPinyin.dll'
$newDll=Join-Path $new 'AiPinyin.dll'
$knownDlls=@($oldDll,$newDll)+@($previous|ForEach-Object {Join-Path $_ 'AiPinyin.dll'})
function Assert-PlainPath([string]$path){
    if((Test-Path -LiteralPath $path) -and ((Get-Item -Force -LiteralPath $path).Attributes -band [IO.FileAttributes]::ReparsePoint)){throw "Unexpected link at $path"}
}
Assert-PlainPath $dst
Assert-PlainPath $new
if($Action -eq 'Update'){
    if(-not (Test-Path -LiteralPath $server)){throw 'Existing keyboard registration not found. Use Install for a new installation.'}
    $current=(Get-Item -LiteralPath $server).GetValue('')
    if($current -notin $knownDlls){throw "Unexpected keyboard registration. No changes made."}
    if(-not (Test-Path -LiteralPath $current -PathType Leaf)){throw 'Previous DLL not found.'}
    foreach($file in $files){if(-not (Test-Path -LiteralPath (Join-Path $PSScriptRoot $file) -PathType Leaf)){throw "Missing $file"}}
    $created=$false
    try {
        if(-not (Test-Path -LiteralPath $new)){New-Item -ItemType Directory -Path $new -ErrorAction Stop | Out-Null;$created=$true}
        foreach($file in $files){
            $source=Join-Path $PSScriptRoot $file
            $target=Join-Path $new $file
            Assert-PlainPath $target
            if($created){Copy-Item -LiteralPath $source -Destination $target}
            if(-not (Test-Path -LiteralPath $target -PathType Leaf) -or (Get-FileHash -LiteralPath $source).Hash -ne (Get-FileHash -LiteralPath $target).Hash){throw "Release verification failed for $file"}
        }
        # A single registry value switches future COM loads. Existing processes can keep their mapped DLL.
        if($current -ne $newDll){Set-Item -LiteralPath $server -Value $newDll}
    }catch{
        if($created -and ((Get-Item -LiteralPath $server).GetValue('') -ne $newDll)){
            foreach($file in $files){$target=Join-Path $new $file;if(Test-Path -LiteralPath $target -PathType Leaf){Remove-Item -LiteralPath $target}}
            if(-not (Get-ChildItem -LiteralPath $new -Force)){Remove-Item -LiteralPath $new}
        }
        throw
    }
    Write-Host 'Updated. Reopen applications to load the new keyboard. User settings were not changed.'
    return
}
if($Action -eq 'Install'){
    if((Test-Path -LiteralPath $cls) -or (Test-Path -LiteralPath $dst)){throw 'Existing registration or folder. Uninstall the previous copy first.'}
    foreach($file in $files){if(-not (Test-Path -LiteralPath (Join-Path $PSScriptRoot $file) -PathType Leaf)){throw "Missing $file"}}
    New-Item -ItemType Directory -Path $dst | Out-Null
    try{
        foreach($file in $files){Copy-Item -LiteralPath (Join-Path $PSScriptRoot $file) -Destination $dst}
        New-Item -Path $server -Force | Out-Null
        Set-Item -LiteralPath $server -Value (Join-Path $dst AiPinyin.dll)
        New-ItemProperty -LiteralPath $server -Name ThreadingModel -Value Apartment -PropertyType String | Out-Null
        & (Join-Path $dst Profile.exe) register
        if($LASTEXITCODE){throw 'Windows TSF registration failed.'}
    }catch{
        if(Test-Path -LiteralPath $server){Remove-Item -LiteralPath $server}
        if(Test-Path -LiteralPath $cls){Remove-Item -LiteralPath $cls}
        foreach($file in $files){$p=Join-Path $dst $file;if(Test-Path -LiteralPath $p){Remove-Item -LiteralPath $p}}
        if(-not (Get-ChildItem -LiteralPath $dst -Force)){Remove-Item -LiteralPath $dst}
        throw
    }
    Write-Host 'Installed. Select AI Pinyin under Chinese (Simplified) with Win+Space. Your default was not changed by this installer.'
}else{
    if((Test-Path -LiteralPath $server) -and ((Get-Item -LiteralPath $server).GetValue('') -notin $knownDlls)){throw 'Unexpected registration path. No changes made.'}
    if(Test-Path -LiteralPath $server){
        & (Join-Path $dst Profile.exe) unregister
        if($LASTEXITCODE){throw 'Windows TSF unregistration failed.'}
        Remove-Item -LiteralPath $server
        Remove-Item -LiteralPath $cls
    }
    foreach($release in ($previous+@($new))){
        Assert-PlainPath $release
        if(Test-Path -LiteralPath $release){
            foreach($file in $files){$p=Join-Path $release $file;Assert-PlainPath $p;if(Test-Path -LiteralPath $p -PathType Leaf){Remove-Item -LiteralPath $p}}
            if(-not (Get-ChildItem -LiteralPath $release -Force)){Remove-Item -LiteralPath $release}
        }
    }
    foreach($file in $files){$p=Join-Path $dst $file;if(Test-Path -LiteralPath $p){Remove-Item -LiteralPath $p}}
    if((Test-Path -LiteralPath $dst) -and -not (Get-ChildItem -LiteralPath $dst -Force)){Remove-Item -LiteralPath $dst}
    Write-Host 'Uninstalled. Run Cloud-Off.cmd under your own account to remove any saved API key.'
}
