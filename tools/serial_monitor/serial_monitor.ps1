$ErrorActionPreference = "SilentlyContinue"

# HAL firmware: control + leveling data on USART2 = COM6
# override with first arg: <this bat file> COM5
if ($args.Count -ge 1) { $portName = $args[0] } else { $portName = "COM6" }

$base    = Split-Path -Parent $MyInvocation.MyCommand.Path
$cmdFile = Join-Path $base "命令.txt"

$sp = New-Object System.IO.Ports.SerialPort($portName,115200,'None',8,'One')
$sp.ReadTimeout = 300
try {
    $sp.Open()
} catch {
    Write-Host ("Cannot open " + $portName + " : " + $_.Exception.Message) -ForegroundColor Red
    Read-Host "Press Enter to exit"
    exit
}

Write-Host ""
Write-Host ("  Port : " + $portName + "   Baud : 115200") -ForegroundColor Cyan
Write-Host "  HOW TO SEND: edit 命令.txt, save (Ctrl+S), command goes out." -ForegroundColor Yellow
Write-Host "  ----------------------------------------"

$last = (Get-Item $cmdFile).LastWriteTime

while ($true) {
    $d = $sp.ReadExisting()
    if ($d.Length -gt 0) { [Console]::Out.Write($d) }

    $cur = (Get-Item $cmdFile).LastWriteTime
    if ($cur -ne $last) {
        $last = $cur
        Start-Sleep -Milliseconds 120
        foreach ($l in (Get-Content $cmdFile -Encoding UTF8)) {
            $t = $l.Trim()
            if ($t.Length -gt 0) { $sp.Write($t + "`r`n") }
        }
    }
    Start-Sleep -Milliseconds 20
}
