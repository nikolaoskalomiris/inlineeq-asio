[CmdletBinding(DefaultParameterSetName='ByName')]
param(
    [Parameter(ParameterSetName='ByName')]
    [string]$AsioName,

    [Parameter(ParameterSetName='ByClsid')]
    [string]$Clsid,

    [switch]$List
)

$ErrorActionPreference = 'Stop'
$asioRoot = 'HKLM:\SOFTWARE\ASIO'
$config = 'HKCU:\Software\InlineEQ ASIO'
$proxyClsid = '{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}'

$drivers = @(
    Get-ChildItem -LiteralPath $asioRoot | ForEach-Object {
        $p = Get-ItemProperty -LiteralPath $_.PSPath
        if ($p.CLSID) {
            [pscustomobject]@{
                Key = $_.PSChildName
                Description = [string]$p.Description
                CLSID = [string]$p.CLSID
            }
        }
    } | Where-Object { $_.CLSID -ne $proxyClsid }
)

if ($List -or ((-not $AsioName) -and (-not $Clsid))) {
    $drivers | Sort-Object Key | Format-Table -AutoSize
    if ((-not $AsioName) -and (-not $Clsid)) { return }
}

if ($PSCmdlet.ParameterSetName -eq 'ByClsid') {
    [array]$matches = @(
        $drivers | Where-Object { $_.CLSID -ieq $Clsid }
    )
} else {
    [array]$matches = @(
        $drivers | Where-Object {
            $_.Key -ieq $AsioName -or $_.Description -ieq $AsioName
        }
    )
}

$matchCount = @($matches).Count
if ($matchCount -ne 1) {
    throw "Expected exactly one installed ASIO backend match; found $matchCount. Use -List to inspect candidates."
}

$selected = @($matches)[0]
New-Item -Path $config -Force | Out-Null
New-ItemProperty -Path $config -Name BackendCLSID -Value $selected.CLSID -PropertyType String -Force | Out-Null
New-ItemProperty -Path $config -Name BackendName -Value $selected.Key -PropertyType String -Force | Out-Null

"Configured InlineEQ ASIO backend:"
$selected | Format-List
