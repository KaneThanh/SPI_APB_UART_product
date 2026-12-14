# Build app bằng csc của .NET Framework (giống app UartConsole của nhóm), không cần Visual Studio.
$ErrorActionPreference = 'Stop'
$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
if (!(Test-Path -LiteralPath $csc)) { throw 'Không thấy csc.exe của .NET Framework.' }
& $csc /nologo /target:winexe /codepage:65001 /reference:System.dll /reference:System.Core.dll /reference:System.Drawing.dll /reference:System.Windows.Forms.dll "/out:$PSScriptRoot\UartDemo.exe" "$PSScriptRoot\UartDemoApp.cs" "$PSScriptRoot\IpStatus.cs" "$PSScriptRoot\SelfTest.cs" "$PSScriptRoot\DataLink.cs"
if ($LASTEXITCODE -ne 0) { throw 'Build lỗi.' }
Write-Output "Built $PSScriptRoot\UartDemo.exe"
