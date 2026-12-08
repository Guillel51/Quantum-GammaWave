# List the Windows optional features that could carry WSL, and write them to build\win_features.txt
$out = Join-Path $PSScriptRoot '..\build\win_features.txt'
$all = Get-WindowsOptionalFeature -Online
"TOTAL=" + $all.Count | Out-File -Encoding utf8 $out
$all | Where-Object { $_.FeatureName -match 'Linux|Virtual|Hyper|Container|Lxss' } |
    Select-Object FeatureName, State |
    Format-Table -AutoSize | Out-File -Encoding utf8 -Append $out
"wsl.exe present: " + (Test-Path C:\Windows\System32\wsl.exe) | Out-File -Encoding utf8 -Append $out
