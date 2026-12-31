# One-shot inventory. No network operations, service changes, benchmarking or telemetry.
# Windows PowerShell 5.1+; results report hardware capabilities, not proven performance.
$ErrorActionPreference = 'Stop'
$cpu = @(Get-CimInstance -ClassName Win32_Processor | ForEach-Object {
    [ordered]@{ model = $_.Name; cores = $_.NumberOfCores; logical = $_.NumberOfLogicalProcessors }
})
$computer = Get-CimInstance -ClassName Win32_ComputerSystem
$gpu = @(Get-CimInstance -ClassName Win32_VideoController | ForEach-Object {
    [ordered]@{ model = $_.Name; driver = $_.DriverVersion; width = $_.CurrentHorizontalResolution; height = $_.CurrentVerticalResolution; refresh_hz = $_.CurrentRefreshRate }
})
# AdapterRAM is a 32-bit property, so it is intentionally omitted: unreliable for >4 GiB.
# Controller display modes may be missing or reflect a secondary adapter.
[ordered]@{schema=1; cpu=$cpu; ram_bytes=[uint64]$computer.TotalPhysicalMemory; gpu=$gpu; active_renderer='unverified'; vram_budget='unverified'} | ConvertTo-Json -Depth 6
