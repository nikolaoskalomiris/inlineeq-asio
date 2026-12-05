[CmdletBinding()]
param()

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot
$tool = Join-Path $repoRoot 'tools\Get-OpraCatalog.ps1'
$fixture = Join-Path $repoRoot 'tests\opra-catalog\mini-database_v1.jsonl'
$tempRoot = Join-Path ([System.IO.Path]::GetTempPath()) ('InlineEQ-OpraCatalogTest-' + [Guid]::NewGuid().ToString('N'))

try {
    New-Item -ItemType Directory -Path $tempRoot -Force | Out-Null

    $search = @(& $tool -Action Search -DatabasePath $fixture -Query 'Example One')
    if ($search.Count -ne 1 -or
        -not $search[0].Supported -or
        $search[0].BandCount -ne 3 -or
        [double]$search[0].PreampDb -ne -4.5) {
        throw 'OPRA catalog search fixture failed.'
    }
    'OPRA_CATALOG_SEARCH=PASS'

    $output = Join-Path $tempRoot 'Example-One.json'
    $import = @(& $tool -Action Import -DatabasePath $fixture -Id 'acme:example_one::reference' -OutputPath $output)
    if ($import.Count -ne 1) {
        throw 'OPRA import did not return exactly one result.'
    }

    $preset = Get-Content -LiteralPath $output -Raw | ConvertFrom-Json
    if ([int]$preset.schema -ne 1 -or
        [double]$preset.preampDb -ne -4.5 -or
        @($preset.channels).Count -ne 2 -or
        [int]$preset.channels[0] -ne 0 -or
        [int]$preset.channels[1] -ne 1 -or
        @($preset.filters).Count -ne 3 -or
        [string]$preset.filters[0].type -ne 'LSC' -or
        [string]$preset.filters[1].type -ne 'PK' -or
        [string]$preset.filters[2].type -ne 'HSC') {
        throw 'Imported InlineEQ preset does not match the deterministic fixture.'
    }

    $provenancePath = [System.IO.Path]::ChangeExtension($output,'.opra-provenance.json')
    $provenance = Get-Content -LiteralPath $provenancePath -Raw | ConvertFrom-Json
    if ([string]$provenance.sourceProject -ne 'OPRA' -or
        [string]$provenance.sourceProfileId -ne 'acme:example_one::reference' -or
        [string]$provenance.creator -ne 'Fixture Author' -or
        [string]$provenance.datasetLicense -ne 'CC BY-SA 4.0') {
        throw 'OPRA provenance sidecar does not match the deterministic fixture.'
    }
    'OPRA_CATALOG_IMPORT=PASS'
    'OPRA_CATALOG_PROVENANCE=PASS'

    $unsupported = @(& $tool -Action Search -DatabasePath $fixture -Query 'Unsupported Example')
    if ($unsupported.Count -ne 1 -or
        $unsupported[0].Supported -or
        $unsupported[0].UnsupportedReason -notmatch 'low_pass') {
        throw 'Unsupported OPRA filter classification did not fail closed.'
    }

    $failedClosed = $false
    try {
        & $tool -Action Import -DatabasePath $fixture -Id 'acme:unsupported::lowpass' -OutputPath (Join-Path $tempRoot 'unsupported.json') | Out-Null
    }
    catch {
        if ($_.Exception.Message -match 'Unsupported OPRA band type: low_pass') {
            $failedClosed = $true
        }
        else {
            throw
        }
    }

    if (-not $failedClosed) {
        throw 'Unsupported OPRA filter import did not fail closed.'
    }

    'OPRA_CATALOG_UNSUPPORTED_FAIL_CLOSED=PASS'
    'OPRA_CATALOG_TEST=PASS'
}
finally {
    if (Test-Path -LiteralPath $tempRoot) {
        Remove-Item -LiteralPath $tempRoot -Recurse -Force -ErrorAction SilentlyContinue
    }
}
