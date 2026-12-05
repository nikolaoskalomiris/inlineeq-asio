[CmdletBinding()]
param(
    [ValidateSet('Catalog','Search','Refresh','Import')]
    [string]$Action = 'Search',
    [string]$Query = '',
    [string]$Id = '',
    [string]$DatabasePath = (Join-Path $env:LOCALAPPDATA 'InlineEQ\Catalog\OPRA\database_v1.jsonl'),
    [string]$DatabaseUri = 'https://raw.githubusercontent.com/opra-project/OPRA/main/dist/database_v1.jsonl',
    [string]$OutputPath = ''
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$datasetLicense = 'CC BY-SA 4.0'
$opraRepository = 'https://github.com/opra-project/OPRA'
$maxFilterCount = 64

function Get-OptionalPropertyValue {
    param(
        [Parameter(Mandatory=$true)]$Object,
        [Parameter(Mandatory=$true)][string]$Name,
        $DefaultValue = $null
    )

    if ($null -eq $Object) {
        return $DefaultValue
    }

    $property = $Object.PSObject.Properties[$Name]
    if ($null -eq $property) {
        return $DefaultValue
    }

    return $property.Value
}

function Get-OpraDatabase {
    param([Parameter(Mandatory=$true)][string]$Path)

    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "OPRA database is missing: $Path. Run -Action Refresh or provide -DatabasePath."
    }

    $vendors = @{}
    $products = @{}
    $eqRecords = New-Object System.Collections.Generic.List[object]
    $lineNumber = 0

    foreach ($line in Get-Content -LiteralPath $Path) {
        ++$lineNumber

        if ([string]::IsNullOrWhiteSpace($line)) {
            continue
        }

        try {
            $record = $line | ConvertFrom-Json
        }
        catch {
            throw "Invalid OPRA JSONL at line ${lineNumber}: $($_.Exception.Message)"
        }

        $recordType = [string]$record.type
        $recordId = [string]$record.id

        if ([string]::IsNullOrWhiteSpace($recordType) -or
            [string]::IsNullOrWhiteSpace($recordId) -or
            $null -eq $record.data) {
            throw "Malformed OPRA record at line $lineNumber."
        }

        switch ($recordType) {
            'vendor' {
                $vendors[$recordId] = [string]$record.data.name
            }
            'product' {
                $products[$recordId] = $record.data
            }
            'eq' {
                $eqRecords.Add($record)
            }
        }
    }

    if ($vendors.Count -eq 0 -or $products.Count -eq 0 -or $eqRecords.Count -eq 0) {
        throw 'OPRA database does not contain vendor, product and EQ records.'
    }

    return [pscustomobject]@{
        Vendors = $vendors
        Products = $products
        EqRecords = @($eqRecords)
    }
}

function Get-OpraEqCompatibility {
    param([Parameter(Mandatory=$true)]$EqData)

    if ([string]$EqData.type -ne 'parametric_eq') {
        return [pscustomobject]@{ Supported = $false; Reason = "Unsupported EQ type: $([string]$EqData.type)" }
    }

    $parameters = Get-OptionalPropertyValue -Object $EqData -Name 'parameters'
    if ($null -eq $parameters) {
        return [pscustomobject]@{ Supported = $false; Reason = 'OPRA profile is missing parameters.' }
    }

    $preampValue = Get-OptionalPropertyValue -Object $parameters -Name 'gain_db' -DefaultValue 0.0
    $preamp = [double]$preampValue
    if ($preamp -lt -120.0 -or $preamp -gt 24.0) {
        return [pscustomobject]@{ Supported = $false; Reason = "Preamp is outside InlineEQ schema-v1 range: $preamp dB" }
    }

    $bandsValue = Get-OptionalPropertyValue -Object $parameters -Name 'bands' -DefaultValue @()
    $bands = @($bandsValue)
    if ($bands.Count -gt $maxFilterCount) {
        return [pscustomobject]@{ Supported = $false; Reason = "Profile has $($bands.Count) bands; InlineEQ v0.39 capacity is $maxFilterCount." }
    }

    foreach ($band in $bands) {
        $type = [string]$band.type
        if ($type -notin @('peak_dip','low_shelf','high_shelf')) {
            return [pscustomobject]@{ Supported = $false; Reason = "Unsupported OPRA band type: $type" }
        }

        $frequencyValue = Get-OptionalPropertyValue -Object $band -Name 'frequency'
        $qValue = Get-OptionalPropertyValue -Object $band -Name 'q'
        if ($null -eq $frequencyValue) {
            return [pscustomobject]@{ Supported = $false; Reason = 'OPRA band is missing frequency.' }
        }
        if ($null -eq $qValue) {
            return [pscustomobject]@{ Supported = $false; Reason = "OPRA band '$type' is missing Q." }
        }

        $frequency = [double]$frequencyValue
        $gain = [double](Get-OptionalPropertyValue -Object $band -Name 'gain_db' -DefaultValue 0.0)
        $q = [double]$qValue

        if ($frequency -le 0.0 -or $frequency -gt 100000.0) {
            return [pscustomobject]@{ Supported = $false; Reason = "Band frequency is outside InlineEQ schema-v1 range: $frequency Hz" }
        }
        if ($gain -lt -60.0 -or $gain -gt 60.0) {
            return [pscustomobject]@{ Supported = $false; Reason = "Band gain is outside InlineEQ schema-v1 range: $gain dB" }
        }
        if ($q -le 0.0 -or $q -gt 100.0) {
            return [pscustomobject]@{ Supported = $false; Reason = "Band Q is outside InlineEQ schema-v1 range: $q" }
        }
    }

    return [pscustomobject]@{ Supported = $true; Reason = '' }
}

function Convert-ToCatalogItem {
    param(
        [Parameter(Mandatory=$true)]$Database,
        [Parameter(Mandatory=$true)]$Record
    )

    $data = $Record.data
    $productId = [string](Get-OptionalPropertyValue -Object $data -Name 'product_id' -DefaultValue '')
    $product = $null
    if ($Database.Products.ContainsKey($productId)) {
        $product = $Database.Products[$productId]
    }

    $vendorId = ''
    $productName = $productId
    if ($null -ne $product) {
        $vendorId = [string](Get-OptionalPropertyValue -Object $product -Name 'vendor_id' -DefaultValue '')
        $candidateProductName = [string](Get-OptionalPropertyValue -Object $product -Name 'name' -DefaultValue '')
        if (-not [string]::IsNullOrWhiteSpace($candidateProductName)) {
            $productName = $candidateProductName
        }
    }

    $vendorName = $vendorId
    if (-not [string]::IsNullOrWhiteSpace($vendorId) -and
        $Database.Vendors.ContainsKey($vendorId)) {
        $vendorName = [string]$Database.Vendors[$vendorId]
    }

    $compatibility = Get-OpraEqCompatibility -EqData $data
    $parameters = Get-OptionalPropertyValue -Object $data -Name 'parameters'
    $bands = @()
    $preamp = 0.0
    if ($null -ne $parameters) {
        $bands = @(Get-OptionalPropertyValue -Object $parameters -Name 'bands' -DefaultValue @())
        $preamp = [double](Get-OptionalPropertyValue -Object $parameters -Name 'gain_db' -DefaultValue 0.0)
    }

    return [pscustomobject]@{
        Id = [string]$Record.id
        Vendor = $vendorName
        Product = $productName
        Author = [string](Get-OptionalPropertyValue -Object $data -Name 'author' -DefaultValue '')
        Details = [string](Get-OptionalPropertyValue -Object $data -Name 'details' -DefaultValue '')
        SourceLink = [string](Get-OptionalPropertyValue -Object $data -Name 'link' -DefaultValue '')
        PreampDb = $preamp
        BandCount = $bands.Count
        Supported = [bool]$compatibility.Supported
        UnsupportedReason = [string]$compatibility.Reason
    }
}

function Get-OpraCatalog {
    param([Parameter(Mandatory=$true)]$Database)

    $items = New-Object System.Collections.Generic.List[object]
    foreach ($record in $Database.EqRecords) {
        $items.Add((Convert-ToCatalogItem -Database $Database -Record $record))
    }

    return @($items)
}

function Select-OpraCatalog {
    param(
        [Parameter(Mandatory=$true)][object[]]$Items,
        [Parameter(Mandatory=$true)][string]$Text
    )

    if ([string]::IsNullOrWhiteSpace($Text)) {
        return @($Items)
    }

    $needle = $Text.Trim()
    return @(
        $Items | Where-Object {
            $_.Id.IndexOf($needle,[System.StringComparison]::OrdinalIgnoreCase) -ge 0 -or
            $_.Vendor.IndexOf($needle,[System.StringComparison]::OrdinalIgnoreCase) -ge 0 -or
            $_.Product.IndexOf($needle,[System.StringComparison]::OrdinalIgnoreCase) -ge 0 -or
            $_.Author.IndexOf($needle,[System.StringComparison]::OrdinalIgnoreCase) -ge 0 -or
            $_.Details.IndexOf($needle,[System.StringComparison]::OrdinalIgnoreCase) -ge 0
        }
    )
}

function Get-SafePresetName {
    param([Parameter(Mandatory=$true)][string]$Text)

    $name = $Text
    foreach ($invalid in [System.IO.Path]::GetInvalidFileNameChars()) {
        $name = $name.Replace([string]$invalid, '_')
    }

    return $name.Trim()
}

function Convert-OpraEqToInlineEqPreset {
    param(
        [Parameter(Mandatory=$true)]$Database,
        [Parameter(Mandatory=$true)]$Record
    )

    $item = Convert-ToCatalogItem -Database $Database -Record $Record
    if (-not $item.Supported) {
        throw "OPRA profile '$($item.Id)' cannot be imported: $($item.UnsupportedReason)"
    }

    $typeMap = @{
        'peak_dip' = 'PK'
        'low_shelf' = 'LSC'
        'high_shelf' = 'HSC'
    }

    $filters = @()
    $parameters = Get-OptionalPropertyValue -Object $Record.data -Name 'parameters'
    foreach ($band in @(Get-OptionalPropertyValue -Object $parameters -Name 'bands' -DefaultValue @())) {
        $filters += [ordered]@{
            type = [string]$typeMap[[string]$band.type]
            frequencyHz = [double](Get-OptionalPropertyValue -Object $band -Name 'frequency')
            gainDb = [double](Get-OptionalPropertyValue -Object $band -Name 'gain_db' -DefaultValue 0.0)
            q = [double](Get-OptionalPropertyValue -Object $band -Name 'q')
        }
    }

    $descriptionParts = @(
        'Imported from OPRA.'
        ('Creator: ' + $item.Author + '.')
    )
    if (-not [string]::IsNullOrWhiteSpace($item.Details)) {
        $descriptionParts += ($item.Details.Trim().TrimEnd('.') + '.')
    }
    $descriptionParts += 'See the adjacent OPRA provenance sidecar for source and license information.'

    return [ordered]@{
        schema = 1
        name = ($item.Vendor + ' ' + $item.Product + ' - ' + $item.Author).Trim()
        description = ($descriptionParts -join ' ')
        channels = @(0,1)
        preampDb = [double]$item.PreampDb
        filters = $filters
    }
}

if ($Action -eq 'Refresh') {
    $parent = Split-Path -Parent $DatabasePath
    if ([string]::IsNullOrWhiteSpace($parent)) {
        throw 'DatabasePath must include a parent directory for Refresh.'
    }

    New-Item -ItemType Directory -Path $parent -Force | Out-Null
    $tempPath = Join-Path $parent ('.opra-download-' + [System.Diagnostics.Process]::GetCurrentProcess().Id + '.jsonl')

    try {
        $previousProtocol = [Net.ServicePointManager]::SecurityProtocol
        try {
            [Net.ServicePointManager]::SecurityProtocol = $previousProtocol -bor [Net.SecurityProtocolType]::Tls12
            Invoke-WebRequest -Uri $DatabaseUri -OutFile $tempPath -UseBasicParsing
        }
        finally {
            [Net.ServicePointManager]::SecurityProtocol = $previousProtocol
        }

        $download = Get-Item -LiteralPath $tempPath
        if ($download.Length -lt 1024) {
            throw "Downloaded OPRA database is unexpectedly small: $($download.Length) bytes."
        }

        $validated = Get-OpraDatabase -Path $tempPath
        if ($validated.EqRecords.Count -eq 0) {
            throw 'Downloaded OPRA database contains no EQ records.'
        }

        if (Test-Path -LiteralPath $DatabasePath) {
            Remove-Item -LiteralPath $DatabasePath -Force
        }
        Move-Item -LiteralPath $tempPath -Destination $DatabasePath

        $databaseFile = Get-Item -LiteralPath $DatabasePath
        $metadataPath = $DatabasePath + '.metadata.json'
        [ordered]@{
            schema = 1
            sourceProject = 'OPRA'
            sourceUrl = $DatabaseUri
            opraRepository = $opraRepository
            datasetLicense = $datasetLicense
            fetchedUtc = [DateTime]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ss.fffZ',[System.Globalization.CultureInfo]::InvariantCulture)
            bytes = [Int64]$databaseFile.Length
            sha256 = (Get-FileHash -LiteralPath $databaseFile.FullName -Algorithm SHA256).Hash
        } | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $metadataPath -Encoding UTF8

        [pscustomobject]@{
            DatabasePath = $databaseFile.FullName
            MetadataPath = [System.IO.Path]::GetFullPath($metadataPath)
            Bytes = [Int64]$databaseFile.Length
            SHA256 = (Get-FileHash -LiteralPath $databaseFile.FullName -Algorithm SHA256).Hash
            EqCount = $validated.EqRecords.Count
        }
    }
    finally {
        if (Test-Path -LiteralPath $tempPath) {
            Remove-Item -LiteralPath $tempPath -Force -ErrorAction SilentlyContinue
        }
    }

    return
}

$database = Get-OpraDatabase -Path $DatabasePath
$catalog = @(Get-OpraCatalog -Database $database)

if ($Action -eq 'Catalog') {
    $catalog
    return
}

if ($Action -eq 'Search') {
    if ([string]::IsNullOrWhiteSpace($Query)) {
        throw 'Search requires -Query.'
    }

    @(Select-OpraCatalog -Items $catalog -Text $Query)
    return
}

if ($Action -eq 'Import') {
    if ([string]::IsNullOrWhiteSpace($Id)) {
        throw 'Import requires an exact -Id from Catalog/Search.'
    }

    $matches = @($database.EqRecords | Where-Object {
        [string]::Equals([string]$_.id,$Id,[System.StringComparison]::Ordinal)
    })

    if ($matches.Count -ne 1) {
        throw "Expected exactly one OPRA profile with id '$Id'; found $($matches.Count)."
    }

    $item = Convert-ToCatalogItem -Database $database -Record $matches[0]
    $preset = Convert-OpraEqToInlineEqPreset -Database $database -Record $matches[0]

    if ([string]::IsNullOrWhiteSpace($OutputPath)) {
        $outputDirectory = Join-Path $env:LOCALAPPDATA 'InlineEQ\ImportedPresets'
        $safeName = Get-SafePresetName -Text ($preset.name + '.json')
        $OutputPath = Join-Path $outputDirectory $safeName
    }

    $outputFull = [System.IO.Path]::GetFullPath($OutputPath)
    $outputParent = Split-Path -Parent $outputFull
    if (-not (Test-Path -LiteralPath $outputParent)) {
        New-Item -ItemType Directory -Path $outputParent -Force | Out-Null
    }

    $preset | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $outputFull -Encoding UTF8

    $provenancePath = [System.IO.Path]::ChangeExtension($outputFull,'.opra-provenance.json')
    [ordered]@{
        schema = 1
        sourceProject = 'OPRA'
        sourceProfileId = $item.Id
        creator = $item.Author
        details = $item.Details
        sourceLink = $item.SourceLink
        datasetUrl = $DatabaseUri
        opraRepository = $opraRepository
        datasetLicense = $datasetLicense
        adapterLicense = $datasetLicense
        transformation = 'Mapped OPRA parametric_eq peak_dip/low_shelf/high_shelf bands to InlineEQ schema-v1 PK/LSC/HSC without changing frequency, gain or Q values.'
        importedUtc = [DateTime]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ss.fffZ',[System.Globalization.CultureInfo]::InvariantCulture)
        inlineEqPresetPath = $outputFull
    } | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $provenancePath -Encoding UTF8

    [pscustomobject]@{
        Id = $item.Id
        PresetPath = $outputFull
        ProvenancePath = $provenancePath
        Vendor = $item.Vendor
        Product = $item.Product
        Author = $item.Author
        BandCount = $item.BandCount
        PreampDb = $item.PreampDb
    }

    return
}
