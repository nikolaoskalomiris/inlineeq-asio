$ErrorActionPreference = 'Stop'
$config = 'HKCU:\Software\InlineEQ ASIO'
$asioRoot = 'HKLM:\SOFTWARE\ASIO'

if (-not (Test-Path -LiteralPath $config)) {
    throw 'InlineEQ backend is not configured. Run configure-backend.ps1 first.'
}

$c = Get-ItemProperty -LiteralPath $config
if (-not $c.BackendCLSID -or -not $c.BackendName) {
    throw 'InlineEQ backend configuration is incomplete.'
}

$installed = @(
    Get-ChildItem -LiteralPath $asioRoot | ForEach-Object {
        $p = Get-ItemProperty -LiteralPath $_.PSPath
        if ($p.CLSID -and ([string]$p.CLSID -ieq [string]$c.BackendCLSID)) {
            [pscustomobject]@{
                Key = $_.PSChildName
                Description = [string]$p.Description
                CLSID = [string]$p.CLSID
            }
        }
    }
)

"Configured selection:"
[pscustomobject]@{
    BackendName = [string]$c.BackendName
    BackendCLSID = [string]$c.BackendCLSID
} | Format-List

if ($installed.Count -ne 1) {
    throw "Configured backend CLSID is not uniquely installed. Matches: $($installed.Count)"
}

"Installed backend match:"
$installed[0] | Format-List
