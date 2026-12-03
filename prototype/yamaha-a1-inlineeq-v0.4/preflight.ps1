$ErrorActionPreference = 'Stop'

$root = 'HKLM:\SOFTWARE\ASIO'
$matches = foreach ($key in Get-ChildItem -LiteralPath $root) {
    $p = Get-ItemProperty -LiteralPath $key.PSPath
    if ($key.PSChildName -eq 'Yamaha Steinberg USB ASIO' -or
        $p.Description -eq 'Yamaha Steinberg USB ASIO') {
        [pscustomobject]@{
            RegistryKey = $key.PSChildName
            CLSID       = $p.CLSID
            Description = $p.Description
        }
    }
}

if (-not $matches) {
    throw 'Yamaha Steinberg USB ASIO was not found under HKLM:\SOFTWARE\ASIO'
}

Write-Host 'Yamaha backend found:' -ForegroundColor Green
$matches | Format-List

Write-Host 'Proxy currently registered:' -ForegroundColor Cyan
$proxy = 'HKLM:\SOFTWARE\ASIO\Yamaha A1 Inline EQ Proxy'
if (Test-Path -LiteralPath $proxy) {
    Get-ItemProperty -LiteralPath $proxy |
        Select-Object CLSID, Description | Format-List
} else {
    Write-Host 'No'
}
