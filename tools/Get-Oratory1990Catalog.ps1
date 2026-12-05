[CmdletBinding()]
param(
    [ValidateSet('Catalog','Search','Download')]
    [string]$Action = 'Catalog',
    [string]$Query = '',
    [string]$OutputPath = '',
    [string]$DownloadDirectory = (Join-Path $env:LOCALAPPDATA 'InlineEQ\Oratory1990')
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$catalogUri = 'https://www.reddit.com/r/oratory1990/wiki/index/list_of_presets.json'
$headers = @{ 'User-Agent' = 'InlineEQ-ASIO development catalog tool/1.0' }

function Get-OratoryCatalog {
    $response = Invoke-RestMethod -Uri $catalogUri -Headers $headers -Method Get

    if ($null -eq $response -or
        $null -eq $response.data -or
        [string]::IsNullOrWhiteSpace([string]$response.data.content_md))
    {
        throw 'Reddit returned no Oratory1990 wiki Markdown content.'
    }

    $markdown = [string]$response.data.content_md

    if ($markdown -notmatch 'Unlicensed commercial use is prohibited')
    {
        throw 'Expected Oratory1990 source-use notice was not found. Refusing to consume an unverified catalog shape.'
    }

    $currentBrand = ''
    $currentModel = ''
    $items = New-Object System.Collections.Generic.List[object]

    foreach ($rawLine in ($markdown -split "\r?\n"))
    {
        $line = $rawLine.Trim()

        if ([string]::IsNullOrWhiteSpace($line) -or
            $line.StartsWith(':--') -or
            $line.StartsWith('Brand|Model|'))
        {
            continue
        }

        $parts = $line -split '\|', 4
        if ($parts.Count -lt 3)
        {
            continue
        }

        $brandField = $parts[0].Trim()
        $modelField = $parts[1].Trim()
        $linkField = $parts[2].Trim()
        $comments = if ($parts.Count -ge 4) { $parts[3].Trim() } else { '' }

        if ($brandField -ne '-' -and
            -not [string]::IsNullOrWhiteSpace($brandField))
        {
            $currentBrand = $brandField
        }

        if ($modelField -ne '-' -and
            -not [string]::IsNullOrWhiteSpace($modelField))
        {
            $currentModel = $modelField
        }

        $match = [regex]::Match(
            $linkField,
            '^\[(?<target>[^\]]+)\]\((?<url>https?://[^)]+)\)$')

        if (-not $match.Success)
        {
            continue
        }

        if ([string]::IsNullOrWhiteSpace($currentBrand) -or
            [string]::IsNullOrWhiteSpace($currentModel))
        {
            continue
        }

        $items.Add(
            [pscustomobject]@{
                Brand = $currentBrand
                Model = $currentModel
                Target = $match.Groups['target'].Value
                Comments = $comments
                SourceUrl = $match.Groups['url'].Value
                CatalogUrl = $catalogUri
            })
    }

    if ($items.Count -eq 0)
    {
        throw 'No Oratory1990 catalog rows were parsed from the current wiki source.'
    }

    return @($items)
}

function Select-OratoryItems {
    param(
        [Parameter(Mandatory=$true)]
        [object[]]$Items,
        [Parameter(Mandatory=$true)]
        [string]$Text
    )

    if ([string]::IsNullOrWhiteSpace($Text))
    {
        return @($Items)
    }

    $needle = $Text.Trim()

    return @(
        $Items |
            Where-Object {
                $_.Brand.IndexOf(
                    $needle,
                    [System.StringComparison]::OrdinalIgnoreCase) -ge 0 -or
                $_.Model.IndexOf(
                    $needle,
                    [System.StringComparison]::OrdinalIgnoreCase) -ge 0 -or
                $_.Target.IndexOf(
                    $needle,
                    [System.StringComparison]::OrdinalIgnoreCase) -ge 0 -or
                $_.Comments.IndexOf(
                    $needle,
                    [System.StringComparison]::OrdinalIgnoreCase) -ge 0
            }
    )
}

function Get-DownloadUri {
    param(
        [Parameter(Mandatory=$true)]
        [string]$SourceUrl
    )

    if ($SourceUrl -match 'dropbox\.com')
    {
        if ($SourceUrl -match '([?&])dl=0(?:&|$)')
        {
            return [regex]::Replace(
                $SourceUrl,
                '([?&])dl=0(?=(&|$))',
                '$1dl=1')
        }

        if ($SourceUrl.Contains('?'))
        {
            return "$SourceUrl&dl=1"
        }

        return "${SourceUrl}?dl=1"
    }

    return $SourceUrl
}

function Get-SafeFileName {
    param(
        [Parameter(Mandatory=$true)]
        $Item
    )

    $uri = [Uri]$Item.SourceUrl
    $name = [Uri]::UnescapeDataString(
        [System.IO.Path]::GetFileName($uri.AbsolutePath))

    if ([string]::IsNullOrWhiteSpace($name) -or
        -not $name.EndsWith('.pdf',[System.StringComparison]::OrdinalIgnoreCase))
    {
        $name = "$($Item.Brand) - $($Item.Model) - $($Item.Target).pdf"
    }

    foreach ($invalid in [System.IO.Path]::GetInvalidFileNameChars())
    {
        $name = $name.Replace([string]$invalid, '_')
    }

    return $name
}

$catalog = @(Get-OratoryCatalog)

if ($Action -eq 'Catalog')
{
    $selected = $catalog
}
elseif ($Action -eq 'Search')
{
    if ([string]::IsNullOrWhiteSpace($Query))
    {
        throw 'Search requires -Query.'
    }

    $selected = @(Select-OratoryItems -Items $catalog -Text $Query)
}
elseif ($Action -eq 'Download')
{
    if ([string]::IsNullOrWhiteSpace($Query))
    {
        throw 'Download requires a bounded -Query. Bulk mirroring is intentionally not implemented.'
    }

    $selected = @(Select-OratoryItems -Items $catalog -Text $Query)

    if ($selected.Count -eq 0)
    {
        throw "No Oratory1990 catalog entries matched: $Query"
    }

    if (-not (Test-Path -LiteralPath $DownloadDirectory))
    {
        New-Item -ItemType Directory -Path $DownloadDirectory -Force | Out-Null
    }

    foreach ($item in $selected)
    {
        $fileName = Get-SafeFileName -Item $item
        $destination = Join-Path $DownloadDirectory $fileName
        $downloadUri = Get-DownloadUri -SourceUrl $item.SourceUrl

        Invoke-WebRequest -Uri $downloadUri -Headers $headers -UseBasicParsing -OutFile $destination

        if (-not (Test-Path -LiteralPath $destination -PathType Leaf))
        {
            throw "Download did not produce a file: $destination"
        }

        $file = Get-Item -LiteralPath $destination

        [pscustomobject]@{
            Brand = $item.Brand
            Model = $item.Model
            Target = $item.Target
            Comments = $item.Comments
            SourceUrl = $item.SourceUrl
            LocalPath = $file.FullName
            Bytes = [Int64]$file.Length
            SHA256 = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
        }
    }

    exit 0
}
else
{
    throw "Unsupported action: $Action"
}

if (-not [string]::IsNullOrWhiteSpace($OutputPath))
{
    $parent = Split-Path -Parent $OutputPath
    if (-not [string]::IsNullOrWhiteSpace($parent) -and
        -not (Test-Path -LiteralPath $parent))
    {
        New-Item -ItemType Directory -Path $parent -Force | Out-Null
    }

    $selected |
        ConvertTo-Json -Depth 4 |
        Set-Content -LiteralPath $OutputPath -Encoding UTF8

    "ORATORY_CATALOG_OUTPUT=$([System.IO.Path]::GetFullPath($OutputPath))"
    "ORATORY_CATALOG_COUNT=$($selected.Count)"
}
else
{
    $selected
}
