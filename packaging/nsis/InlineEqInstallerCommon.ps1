function Write-InstallerLog {
    param([Parameter(Mandatory=$true)][string]$Message)

    $line = '{0} {1}' -f ([DateTimeOffset]::Now.ToString('o')), $Message
    Add-Content -LiteralPath $LogPath -Value $line -Encoding UTF8
}

function Throw-InstallerFailure {
    param(
        [Parameter(Mandatory=$true)][int]$Code,
        [Parameter(Mandatory=$true)][string]$Message
    )

    $script:ExitCode = $Code
    Write-InstallerLog ('FAIL code={0} message={1}' -f $Code, $Message)
    throw $Message
}

function Normalize-FullPath {
    param([Parameter(Mandatory=$true)][string]$Path)
    return [System.IO.Path]::GetFullPath($Path).TrimEnd('\')
}

function Test-PathEqual {
    param(
        [Parameter(Mandatory=$true)][string]$Left,
        [Parameter(Mandatory=$true)][string]$Right
    )

    return [string]::Equals(
        (Normalize-FullPath $Left),
        (Normalize-FullPath $Right),
        [System.StringComparison]::OrdinalIgnoreCase)
}

function Resolve-ContainedPath {
    param(
        [Parameter(Mandatory=$true)][string]$Root,
        [Parameter(Mandatory=$true)][string]$RelativePath
    )

    if ([System.IO.Path]::IsPathRooted($RelativePath))
    {
        Throw-InstallerFailure -Code 50 -Message "Manifest path is rooted: $RelativePath"
    }

    $rootFull = Normalize-FullPath $Root
    $candidate = [System.IO.Path]::GetFullPath((Join-Path $rootFull $RelativePath))
    $prefix = $rootFull + [System.IO.Path]::DirectorySeparatorChar

    if (-not $candidate.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase))
    {
        Throw-InstallerFailure -Code 50 -Message "Manifest path escapes payload root: $RelativePath"
    }

    return $candidate
}
