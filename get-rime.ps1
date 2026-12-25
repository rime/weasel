param (
  [switch]$h, [string]$help, [string]$proxy, [string]$tag, [string]$os, [string]$build_variant, [boolean]$extract, [string]$use
)
if ($h -or $help -eq "--help") {
  $msg = "
  get-rime.ps1

    a Powershell script to get rime lib files

  -h                             show help message
  --help                         show help message
  -proxy [string]                default no proxy, format like http://yourdomain:port
  -tag [string]                  default the latest public release, or tag_name like 1.11.2 or latest(for nightly build)
  -os [string]                   default your running system if it's not set, Windows or macOS optional
  -build_variant [string]        default msvc for Windows, universal for macOS. clang and mingw are optional for Windows too
  -extract [boolean]             default false, 7z in PATH is required
  -use [string]                  dev is for building weasel, weasel is for common usage in weasel(update rime.dll)

  All these params are optional.
  To use some kind of mirror of github, set it up in ~/.git-rime.conf.ps1
  just like example bellow:

  # -----------------------------------------------------------------------------
  # for github mirror
  # get-rime api url
  `$global:api_pat = 'https://api.github.com/repos/rime/librime/releases/'

  # modify download url with -replace in get-rime.ps1, every download link
  `$global:url_pat = 'github'
  `$global:url_replace = 'github'

  # proxy setting, should be set in ~/.get-rime.conf.ps1
  #`$global:proxy_ = 'http://127.0.0.1:8008'

  # only for handling rate limit issue
  # if `$api_pat is not original, don't touch this for security
  #`$global:authorization = '<your token>'
  # -----------------------------------------------------------------------------
  "
  Write-Host $msg
  exit
}
function SafeExit {
  function SafeDelVars {
    param ( $vars)
    $vars | ForEach-Object {
      try {
        Get-Variable -Name $_ -ErrorAction Stop > $null
        Remove-Variable -Name $_ -Scope Global
      } catch { }
    }
  }
  SafeDelVars @("authorization", "proxy_", "api_pat", "url_pat", "url_replace")
  exit
}
# set $os if $os not provide
if (!$os) {
  if ([System.Runtime.InteropServices.RuntimeInformation]::IsOSPlatform([System.Runtime.InteropServices.OSPlatform]::Windows)) {
    $os = "Windows"
  } elseif ([System.Runtime.InteropServices.RuntimeInformation]::IsOSPlatform([System.Runtime.InteropServices.OSPlatform]::OSX)) {
    $os = "macOS"
  }
}
# eixt if $os is not Windows or macOS
if (($os -ne "Windows") -and ($os -ne "macOS")) {
  Write-Host "OS $os not supported, Windows or macOS is required."
  SafeExit
}
# set patterns
# Releases use a version number; older releases and nightlies use a commit hash.
$revision_pattern = '(?:[0-9]+\.[0-9]+\.[0-9]+|[0-9a-fA-F]+)'
if ($os -eq "Windows") {
  if (!$build_variant -or ($build_variant -eq "msvc")) {
    $build_variant = "msvc"
    $pattern = ""
    if ($use -eq "weasel") {
      $pattern = "rime-" + $revision_pattern + "-" + $os + "-" + $build_variant + "-(x64|x86|arm64)\.7z"
    } else {
      $pattern = "rime-(deps-)?" + $revision_pattern + "-" + $os + "-" + $build_variant + "-(x64|x86|arm64)\.7z"
    }
  } elseif ($build_variant -eq "mingw") {
    $pattern = "rime-" + $revision_pattern + "-" + $os + "-" + $build_variant + "\.tar.bz2"
  } elseif ($build_variant -eq "clang") {
    $pattern = "rime-(deps-)?" + $revision_pattern + "-" + $os + "-" + $build_variant + "-x64\.7z"
  }
  $home_dir = $env:UserProfile
} else {
  $build_variant = "universal"
  $pattern = "rime-(deps-)?" + $revision_pattern + "-" + $os + "-" + $build_variant + "\.tar.bz2"
  $home_dir = $HOME
}
if ($PSBoundParameters.ContainsKey("use") -and ($use -eq "weasel" -or $use -eq "dev")) {
  $extract = $true
}

function Get-WeaselArch {
  param ([string]$path)
  $reader = [System.IO.BinaryReader]::new([System.IO.File]::OpenRead($path))
  try {
    if ($reader.BaseStream.Length -lt 0x40 -or $reader.ReadUInt16() -ne 0x5A4D) {
      throw "Invalid PE header in '$path'."
    }
    $reader.BaseStream.Position = 0x3C
    $peOffset = $reader.ReadInt32()
    if ($peOffset -lt 0x40 -or $peOffset -gt ($reader.BaseStream.Length - 6)) {
      throw "Invalid PE header in '$path'."
    }
    $reader.BaseStream.Position = $peOffset
    if ($reader.ReadUInt32() -ne 0x00004550) {
      throw "Invalid PE signature in '$path'."
    }
    $machine = $reader.ReadUInt16()
    switch ($machine) {
      0x014C { return "x86" }
      0x8664 { return "x64" }
      0xAA64 { return "arm64" }
      default { throw ("Unsupported PE machine 0x{0:X4} in '{1}'." -f $machine, $path) }
    }
  } finally {
    $reader.Dispose()
  }
}

if ($os -eq "Windows" -and $use -eq "weasel") {
  if ([Environment]::Is64BitOperatingSystem) {
    $registryPath = "HKLM:\SOFTWARE\WOW6432Node\Rime\Weasel"
  } else {
    $registryPath = "HKLM:\SOFTWARE\Rime\Weasel"
  }
  $weaselRoot = (Get-ItemProperty -Path $registryPath -ErrorAction Stop).'WeaselRoot'
  $servercmd = Join-Path -Path $weaselRoot -ChildPath "WeaselServer.exe"
  $weaselArch = Get-WeaselArch $servercmd
  $pattern = "rime-" + $revision_pattern + "-" + $os + "-" + $build_variant + "-" + $weaselArch + "\.7z"
}
# -Parallel require Powershell 7.0 or greater, default try to use it
$parallel = ($PSVersionTable.PSVersion.Major -ge 7)
# proxy credential
# $username = "your_proxy_username"
# $password = ConvertTo-SecureString "your_proxy_password" -AsPlainText -Force
# $proxyCredential = New-Object System.Management.Automation.PSCredential($username, $password)

# set GitHub API URL
$global:api_pat = "https://api.github.com/repos/rime/librime/releases/"
$global:url_pat = "github"
$global:url_replace = "github"
# if ~/.get-rime.conf.ps1 exist, source it
if (Test-Path "$home_dir/.get-rime.conf.ps1") { & "$home_dir/.get-rime.conf.ps1" }
# if $api_pat not set, use the original api url, in case of conf files not exist
if (!$api_pat) { $api_pat = "https://api.github.com/repos/rime/librime/releases/" }
if ($tag) {
  $apiUrl = $api_pat + "tags/$tag"
} else {
  $apiUrl = $api_pat + "latest"
}
$webRequestParams = @{
  Uri = $apiUrl
  Headers = @{ Accept = "application/vnd.github.v3+json" }
}
if (($api_pat -match "^https://api.github.com.*$") -and $authorization) {
  $webRequestParams.Headers.Authorization = "token $authorization"
} elseif ($authorization) {
  Write-Host "⛔ Caution:
  $api_pat is not original api url
  authorization should be removed or commented for security"
  SafeExit
}

if (!$proxy -and $proxy_) {
  $proxy = $proxy_
}
if ($proxy) {
  $webRequestParams.Proxy = $proxy
  $webRequestParams.ProxyCredential = $proxyCredential
}
# try request response
try {
  $response = Invoke-RestMethod @webRequestParams
} catch {
  Write-Host "❌ Error Invoke-RestMethod @webRequestParams: $($_.Exception.Message)"
  SafeExit
}
# check 7z available
try {
  $null = Get-Command 7z -ErrorAction Stop
  $cmdOk = $true
} catch {
  $cmdOk = $false
  if($extract) {
    Write-Host "❌ Error: 7z is not available. Maybe 7z is not in PATH or not installed";
    $original_7z_url = "https://github.com/ip7z/7zip/releases/download/24.08/7zr.exe";
    if ($url_pat -and $url_replace) {
      $original_7z_url = $original_7z_url -replace $url_pat, $url_replace;
    }
    try {
      Write-Host "We will download 7z console tool from: $original_7z_url";
      Invoke-WebRequest -Uri $original_7z_url -OutFile ".\7z.exe";
      $env:Path += ";$PWD";
      $cmdOk = $true
    } catch{
      Write-Host "Error download 7z commandline tool";
      SafeExit
    }
  }
}
function Stop-WeaselServer {
  param ([string[]]$paths)
  $servers = @(Get-Process WeaselServer -ErrorAction SilentlyContinue | Where-Object { $_.Path -in $paths })
  if ($servers) {
    Stop-Process -InputObject $servers -Force -ErrorAction Stop
    Wait-Process -InputObject $servers -Timeout 5 -ErrorAction Stop
  }
}

if ($os -eq "Windows" -and $build_variant -eq "msvc" -and $use -eq "weasel") {
  if (!$cmdOk) { throw "7z is required to update Weasel." }
  $asset = $response.assets | Where-Object { $_.browser_download_url -match ($pattern + '$') } | Select-Object -First 1
  if (!$asset) { throw "No librime package is available for the installed Weasel architecture ($weaselArch)." }

  $staging = Join-Path ([System.IO.Path]::GetTempPath()) ("weasel-rime-" + [guid]::NewGuid())
  $null = New-Item -ItemType Directory -Path $staging -ErrorAction Stop
  $updateLock = $null
  $ownsLock = $false
  try {
    $url = $asset.browser_download_url
    $archive = Join-Path $staging ([System.IO.Path]::GetFileName($url))
    if ($url_pat -and $url_replace) {
      $url = $url -replace $url_pat, $url_replace
    }
    $downloadParams = @{ Uri = $url; OutFile = $archive; ErrorAction = "Stop" }
    if ($proxy) {
      $downloadParams.Proxy = $proxy
      $downloadParams.ProxyCredential = $webRequestParams.ProxyCredential
    }
    Write-Host "⏳ Downloading $(Split-Path -Leaf $archive)..."
    Invoke-WebRequest @downloadParams
    7z x $archive "-o$staging" -y > $null
    if ($LASTEXITCODE -ne 0) { throw "Could not extract the librime package (7z exit code $LASTEXITCODE)." }

    $dll = Join-Path $staging "dist\lib\rime.dll"
    $pdb = Join-Path $staging "dist\lib\rime.pdb"
    if (!(Test-Path -LiteralPath $dll -PathType Leaf)) { throw "The librime package does not contain rime.dll." }

    # Match the installer; serialize the final check and update, not the download.
    $updateLock = [System.Threading.Mutex]::new($false, 'Global\Rime.Weasel.Update')
    try {
      $ownsLock = $updateLock.WaitOne(0)
    } catch [System.Threading.AbandonedMutexException] {
      $ownsLock = $true
    }
    if (!$ownsLock) {
      throw "Another Weasel installation or update is in progress. Try again after it finishes."
    }
    $currentRoot = (Get-ItemProperty -Path $registryPath -ErrorAction Stop).'WeaselRoot'
    if ($currentRoot -ne $weaselRoot -or (Get-WeaselArch $servercmd) -ne $weaselArch) {
      throw "The Weasel installation changed during download. Run the update again."
    }

    Stop-WeaselServer $servercmd
    try {
      Copy-Item -LiteralPath $dll -Destination $weaselRoot -ErrorAction Stop
      if (Test-Path -LiteralPath $pdb -PathType Leaf) {
        Copy-Item -LiteralPath $pdb -Destination $weaselRoot -ErrorAction Stop
      }
    } finally {
      Start-Process $servercmd -WorkingDirectory $weaselRoot -ErrorAction Stop
    }
    Write-Host "☑  Updated rime.dll for $weaselArch."
  } finally {
    if ($ownsLock) { $updateLock.ReleaseMutex() }
    if ($updateLock) { $updateLock.Dispose() }
    Remove-Item -LiteralPath $staging -Recurse -Force
  }
  SafeExit
}

# check if file already downloaded
$ignore_urls = @()
$files_current_dir = Get-ChildItem -Path . -Name
if ($null -ne $response.assets -and $response.assets.Count -gt 0) {
  $response.assets | ForEach-Object {
    $url = $_.browser_download_url
    if ($url -match "http.*\/([^/]+)$") {
      $filename = $matches[1]
      if ($files_current_dir -contains $filename) {
        $file_info = Get-ChildItem -Path . $filename -ErrorAction SilentlyContinue
        # file size the same as the source
        if ($file_info.Length -eq $_.size) {
          $ignore_urls += $url
        }
      }
    }
  }
}
# start to download files
$fileNames = @()
if ($null -ne $response.assets -and $response.assets.Count -gt 0) {
  if ($parallel) {
    $fileNames += $response.assets | ForEach-Object -Parallel {
      $url = $_.browser_download_url
      if ($using:ignore_urls -contains $url -and $url -match $using:pattern) {
        $fileName = [System.IO.Path]::GetFileName($url)
        Write-Host "☑  $fileName is already in the current directory."
        return $fileName
      }
      if ($using:url_pat -and $using:url_replace) {
        $url = $url -replace $using:url_pat, $using:url_replace
      }
      if ($url -match $using:pattern) {
        $fileName = [System.IO.Path]::GetFileName($url)
        Write-Host "⏳ Downloading $fileName..."
        $downloadParams = @{
          Uri = $url
          OutFile = $fileName
        }
        if ($using:proxy) {
          $downloadParams.Proxy = $using:proxy
          $downloadParams.ProxyCredential = $using:webRequestParams.ProxyCredential
        }
        try {
          Invoke-WebRequest @downloadParams
          Write-Host "☑  Downloaded $fileName to the current directory."
          return $fileName
        } catch {
          Write-Host "❌ Error downloading ${fileName}: $($_.Exception.Message)"
        }
      }
    } -ThrottleLimit 4
  } else {
    $response.assets | ForEach-Object {
      $url = $_.browser_download_url
      if ($url_pat -and $url_replace) {
        $url = $url -replace $url_pat, $url_replace
      }
      if ($ignore_urls -contains $url -and $url -match $pattern) {
        $fileName = [System.IO.Path]::GetFileName($url)
        Write-Host "☑  $fileName is already in the current directory."
        $fileNames += $fileName
      } else {
        if ($url -match $pattern) {
          $fileName = [System.IO.Path]::GetFileName($url)
          Write-Host "⏳ Downloading $fileName..."
          $downloadParams = @{
            Uri = $url
            OutFile = $fileName
          }
          if ($proxy) {
            $downloadParams.Proxy = $proxy
            $downloadParams.ProxyCredential = $webRequestParams.proxyCredential
          }
          try {
            Invoke-WebRequest @downloadParams
            Write-Host "☑  Downloaded $fileName to the current directory."
            $fileNames += $fileName
          } catch {
            Write-Host "❌ Error downloading ${fileName}: $($_.Exception.Message)"
          }
        }
      }
    }
  }
  # $fileNames not empty, 7z available, and $extract is $true, to extract files
  if ($fileNames -and $cmdOk -and $extract) {
    $fileNames.GetEnumerator() | ForEach-Object {
      $outPath = $_ -replace "(\.7z|\.tar\.bz2)|(deps-)", ''
      if ((-not $revision) -and $outPath -match "^rime-($revision_pattern)-") {
        $revision = $matches[1]
      }
      if ($_ -match ".*\.tar\.bz2") {
        $tmpTarFile = $_ -replace '.bz2$', ''
        7z x $_ > $null
        7z x $tmpTarFile -o"$outPath" -y > $null
        Remove-Item $tmpTarFile > $null
      } else {
        7z x $_ * -o"$outPath" -y > $null
      }
      Write-Host "☑  Extracted $_ to $outPath"
    }
    if ($os -eq "Windows" -and $build_variant -eq "msvc") {
      $dir86 = Get-ChildItem -Path $("rime-"+$revision+"-*x86") -Directory
      $dir64 = Get-ChildItem -Path $("rime-"+$revision+"-*x64") -Directory
      $dirArm64 = Get-ChildItem -Path $("rime-"+$revision+"-*arm64") -Directory
      function MyCopyItem {
        param ([string]$src, [string]$subpath, [string]$dest)
        if (-not (Test-Path -Path $dest)) {
          New-Item -ItemType Directory -Path $dest > $null
        }
        if (Test-Path (Join-Path -Path $src -ChildPath $subpath)) {
          Copy-Item "$src\$subpath" $dest -ErrorAction Stop
          Write-Host "☑  $(Split-Path $src -Leaf)\$subpath has been copied to $dest"
        }
      }
      if ( $use -eq "dev"){
        if ((Test-Path ".\include") `
        -and (Test-Path ".\lib") -and (Test-Path ".\lib64") `
        -and (Test-Path ".\output\Win32")) {
          Stop-WeaselServer (("output\WeaselServer.exe", "output\Win32\WeaselServer.exe", "output\ARM64\WeaselServer.exe") |
            ForEach-Object { Join-Path $PWD.Path $_ })
          Remove-Item include\rime_*.h -ErrorAction SilentlyContinue
          MyCopyItem -src $dir86 -subpath "dist\include\rime_*.h" -dest "include\"
          MyCopyItem -src $dir86 -subpath "dist\lib\rime.lib"     -dest "lib\"
          MyCopyItem -src $dir86 -subpath "dist\lib\rime.dll"     -dest "output\Win32\"
          MyCopyItem -src $dir86 -subpath "dist\lib\rime.pdb"     -dest "output\Win32\"
          MyCopyItem -src $dir64 -subpath "dist\lib\rime.lib"     -dest "lib64\"
          MyCopyItem -src $dir64 -subpath "dist\lib\rime.dll"     -dest "output\"
          MyCopyItem -src $dir64 -subpath "dist\lib\rime.pdb"     -dest "output\"
          MyCopyItem -src $dir64 -subpath "share\opencc\*.*"      -dest "output\data\opencc\"
          Remove-Item -Path $dir64 -Recurse -Force -Confirm:$false -ErrorAction SilentlyContinue
          Remove-Item -Path $dir86 -Recurse -Force -Confirm:$false -ErrorAction SilentlyContinue
          if ($dirArm64) {
            MyCopyItem -src $dirArm64 -subpath "dist\lib\rime.lib" -dest "libarm64\"
            MyCopyItem -src $dirArm64 -subpath "dist\lib\rime.dll" -dest "output\ARM64\"
            MyCopyItem -src $dirArm64 -subpath "dist\lib\rime.pdb" -dest "output\ARM64\"
            Remove-Item -Path $dirArm64 -Recurse -Force -Confirm:$false -ErrorAction SilentlyContinue
          }
        } else {
          Write-Host "❌ current directory is not a weasel source directory"
        }
      }
    }
  }
} else {
  Write-Host "❌ Error: No assets found for the latest release."
}
SafeExit
