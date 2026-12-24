param([Parameter(Mandatory)][string]$Installer,
      [ValidateSet('0.17.4','0.18.0','chain','locked','rollback','shortcut','history','collision')][string]$Scenario)
$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or
    $env:GITHUB_REPOSITORY -ne 'abcde1239/weasel' -or ![Environment]::Is64BitProcess) {
  throw 'Only run on a disposable hosted x64 runner in the test fork.'
}
$reg = 'HKLM:\SOFTWARE\WOW6432Node\Rime\Weasel'
$run = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Run'
$hashes = @{
 '0.17.4'='cf509534a8f5f8af9c98ed7cbb8f135439f145a8cbe7e50ede42bb5b5ab45c29'
 '0.18.0'='f2eebdc008df4516a3392fb581885974a1af4a66aef8609bbdc9f7910b9943a8'
}
function Invoke-Checked($file,$options,[int]$expected=0) {
  $p = [Diagnostics.Process]::Start($file,$options)
  if (!$p.WaitForExit(180000)) {throw "Timeout: $file"}
  Write-Host "$(Split-Path $file -Leaf) $options exit=$($p.ExitCode)"
  if ($p.ExitCode -ne $expected) {throw "Expected exit $expected for $file"}
}
function Assert-Server($dir) {
  for ($i=0; $i -lt 80; $i++) {
    $ps = @(Get-Process WeaselServer -ErrorAction SilentlyContinue)
    if ($ps.Count -eq 1 -and $ps[0].Path -eq "$dir\WeaselServer.exe") {return}
    Start-Sleep -Milliseconds 250
  }
  throw "Expected exactly one active server in $dir"
}
function Get-State {
  @((Get-ItemPropertyValue $reg WeaselRoot), (Get-ItemPropertyValue $run WeaselServer),
    (Get-FileHash "$env:windir\System32\weasel.dll").Hash,
    (Get-FileHash "$env:windir\SysWOW64\weasel.dll").Hash) -join ';'
}
if (Test-Path $reg) {throw 'Expected clean machine'}
$lang = New-WinUserLanguageList 'zh-CN'
$lang.Add('en-US')
Set-WinUserLanguageList $lang -Force
$history = $Scenario -in 'history','collision'
$versions = switch ($Scenario) {{$_ -in 'chain','history','collision'} {'0.17.4';'0.18.0'} '0.18.0' {'0.18.0'} default {'0.17.4'}}
foreach ($v in $versions) {
  $name = "weasel-$v.0-installer.exe"
  $file = Join-Path $env:RUNNER_TEMP $name
  Invoke-WebRequest "https://github.com/rime/weasel/releases/download/$v/$name" -UseBasicParsing -OutFile $file
  if ((Get-FileHash $file).Hash -ne $hashes[$v]) {throw 'Release hash mismatch'}
  Invoke-Checked $file '/S'
  $old = Get-ItemPropertyValue $reg WeaselRoot
  if ((Split-Path $old -Leaf) -ne "weasel-$v") { throw "Wrong prior version: $old" }
  Assert-Server $old
  if ($history -and $v -eq '0.17.4') {
    $legacy = $old
    $saved = Join-Path $env:RUNNER_TEMP 'saved174'
    Copy-Item -LiteralPath $legacy -Destination $saved -Recurse
  }
}
$user = Join-Path $env:APPDATA Rime
if (!(Test-Path $user)) {throw 'Missing profile'}
$theme = Join-Path $user weasel.custom.yaml
$words = Join-Path $user custom_phrase.txt
Set-Content $theme 'patch: {"style/font_point": 19}' -Encoding ASCII
Set-Content $words "weaseltest`tweaseltest`t100" -Encoding ASCII
$before = (Get-FileHash @($theme,$words)).Hash -join ':'
if ($history -or $Scenario -eq 'shortcut') {
  $target = $old
  if ($history) {
    # Restore files only: 0.18.0 remains the registered, running version.
    New-Item -ItemType Directory -Path $legacy -Force | Out-Null
    Copy-Item "$saved\*" $legacy -Recurse -Force
    $target = $legacy
    $backup = Join-Path $env:LOCALAPPDATA 'WeaselServer.lnk.bak'
    if (Test-Path $backup) {throw 'Unexpected existing backup'}
    if ($Scenario -eq 'collision') {Set-Content $backup 'keep' -Encoding ASCII}
  }
  $link = Join-Path ([Environment]::GetFolderPath('Startup')) WeaselServer.lnk
  $lnk = (New-Object -ComObject WScript.Shell).CreateShortcut($link)
  $lnk.TargetPath = "$target\WeaselServer.exe"
  $lnk.Save()
  $linkHash = (Get-FileHash $link).Hash
}
if ($Scenario -eq 'rollback') {
  $state = Get-State
  $held = [IO.File]::Open("$env:windir\System32\weasel.dll",'Open','Read','Read')
  try { Invoke-Checked $Installer '/S' 2 } finally { $held.Dispose() }
  if ((Get-State) -ne $state) {throw 'Rollback changed system DLLs, Run or root'}
  Assert-Server $old
  Write-Host 'Rollback verified; retrying without lock.'
}
if ($Scenario -eq 'locked') {
  Add-Type 'using System;using System.Runtime.InteropServices;public class ImageMap { [DllImport("kernel32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr LoadLibraryEx(string name,IntPtr file,uint flags); [DllImport("kernel32.dll")] public static extern bool FreeLibrary(IntPtr h); }'
  $mapped = [ImageMap]::LoadLibraryEx("$env:windir\System32\weasel.dll",[IntPtr]::Zero,1)
  if ($mapped -eq [IntPtr]::Zero) { throw 'Mapping failed' }
}
$expectedExit = if ($Scenario -eq 'collision') {4} else {0}
try { Invoke-Checked $Installer '/S' $expectedExit } finally { if ($mapped) {[void][ImageMap]::FreeLibrary($mapped)} }
$new = Get-ItemPropertyValue $reg WeaselRoot
if ((Split-Path $new -Leaf) -ne 'weasel-0.18.1') {throw 'Wrong target version'}
Assert-Server $new
Invoke-Checked "$new\WeaselServer.exe" '/check-ready'
if ((Get-ItemPropertyValue $run WeaselServer).Trim('"') -ne "$new\WeaselServer.exe") {throw 'Stale Run entry'}
foreach ($pair in @(@('System32','weaselx64.dll'),@('SysWOW64','weasel.dll'))) {
  if ((Get-FileHash "$env:windir\$($pair[0])\weasel.dll").Hash -ne (Get-FileHash "$new\$($pair[1])").Hash) {throw 'Wrong system DLL'}
}
if (Test-Path "$old\WeaselServer.exe") {throw 'Old registered server still launchable'}
if ($Scenario -eq 'shortcut' -and (Get-FileHash $link).Hash -ne $linkHash) {throw 'Silent install moved or changed link'}
if ($history) {
  if ($Scenario -eq 'collision') {
    if ((Get-Content $backup -Raw).Trim() -ne 'keep' -or (Get-FileHash $link).Hash -ne $linkHash) {throw 'Backup collision lost data'}
  } else {
    if ((Test-Path $link) -or (Get-FileHash $backup).Hash -ne $linkHash) {throw 'Missing reversible backup'}
  }
  $oldExe = "$legacy\WeaselServer.exe"
  if ((Get-FileHash $oldExe).Hash -ne (Get-FileHash "$saved\WeaselServer.exe").Hash) {throw 'Historical executable changed'}
  $owner = Get-Process WeaselServer
  # Launch the actual historical binary, even when its link was moved.
  Invoke-Checked $oldExe ''
  $owner.Refresh()
  if ($owner.HasExited) {throw 'Old launcher replaced the new server'}
  Assert-Server $new
  Invoke-Checked "$new\WeaselServer.exe" '/check-ready'
  Write-Host "Historical launcher exited; original PID $($owner.Id) still ready."
  if ($Scenario -eq 'collision') {
    # Simulate the opposite sign-in order using the preserved Startup link.
    Invoke-Checked "$new\WeaselServer.exe" '/quit'
    if (!$owner.WaitForExit(15000)) {throw 'Same-version quit was blocked'}
    Start-Process -FilePath $link
    Assert-Server $legacy
    Invoke-Checked "$new\WeaselServer.exe" "/check-previous:$oldExe"
    Start-Process -FilePath "$new\WeaselServer.exe"
    Assert-Server $new
    Invoke-Checked "$new\WeaselServer.exe" '/check-ready'
    Write-Host 'New launcher reclaimed the endpoint after the old Startup link ran first.'
  }
}
if (((Get-FileHash @($theme,$words)).Hash -join ':') -ne $before) { throw 'Changed user files' }
if (!(Select-String -LiteralPath "$user\build\weasel.yaml" -Pattern '^\s+font_point:\s+19\s*$' -Quiet)) {throw 'Style not deployed'}
Invoke-Checked "$new\uninstall.exe" '/S'
for ($i=0; $i -lt 180 -and ((Test-Path $reg) -or (Test-Path "$new\WeaselServer.exe")); $i++) {Start-Sleep -Milliseconds 500}
if ((Test-Path $reg) -or (Get-Process WeaselServer -ErrorAction SilentlyContinue) -or
    ((Get-Item -LiteralPath $run).GetValueNames() -contains 'WeaselServer') -or (Test-Path "$new\WeaselServer.exe")) {throw 'Incomplete uninstall'}
if (((Get-FileHash @($theme,$words)).Hash -join ':') -ne $before) {throw 'Uninstall changed user files'}
Write-Host "PASS $Scenario"
