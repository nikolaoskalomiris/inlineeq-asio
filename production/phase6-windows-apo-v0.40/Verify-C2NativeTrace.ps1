# Read-only verifier for the five-window JBL C2.2 comparison, not a deployment
# tool. No inference about unobserved blocks, audible fidelity or other routes.
[CmdletBinding(DefaultParameterSetName='File')]
param(
    [Parameter(Mandatory,ParameterSetName='File')][string]$Path,
    [Parameter(Mandatory,ParameterSetName='Memory')][AllowEmptyString()][string[]]$Lines
)
Set-StrictMode -Version 2
$ErrorActionPreference = 'Stop'
if ($PSCmdlet.ParameterSetName -eq 'File') { $Lines = Get-Content -LiteralPath $Path }
$expected = @('playing','paused','other','media','resumed')
$ep = '{A241E400-AAA6-4120-8BB8-D67542198560}'
$windows = [ordered]@{}
$name = ''
foreach ($line in $Lines) {
    if ($line -match '^--- (\w+) ') {
        $name = $Matches[1]
        if ($windows.Count -ge 5 -or $name -ne $expected[$windows.Count]) { throw 'Unexpected window order' }
        $windows[$name] = @()
    } elseif ($line.Trim()) {
        if (!$name) { throw 'Missing window header' }
        $windows[$name] += $line
    }
}
if ($windows.Count -ne 5) { throw 'Incomplete trace' }
$engine = $null
$browser = $null
$last = @{}
$pausedSignal = $null
$checked = 0
foreach ($name in $expected) {
    $block = $windows[$name]
    $events = @($block -match '^C1 pid=')
    $summary = @($block -match '^C1_OBSERVER ')
    if ($summary.Count -ne 1 -or $summary[0] -notmatch '^C1_OBSERVER pid=(\d+) events=(\d+) control=0 read=0 stop=0 lost=0 realtime_lost=0$') {
        throw "$name observer incomplete or errors reported"
    }
    if (!$engine) { $engine = $Matches[1] }
    if ($engine -ne $Matches[1] -or $events.Count -ne [int]$Matches[2]) { throw "$name observer mismatch" }
    $control = $name -in 'other','media'
    if ($control -and ($block -notcontains "REQUEST=--render-shared ENDPOINT={0.0.0.00000000}.$ep CATEGORY=$name" -or
        $block -notcontains 'RELEASED_FRAMES=44100/44100' -or @($block -match '^SHARED_RENDER=PASS .*HR=0x00000000 ').Count -ne 1)) {
        throw "$name missing render evidence"
    }
    $samples = @()
    $probe = $null
    $finished = $false
    foreach ($event in $events) {
        $row = ConvertFrom-StringData ($event.Substring(3) -replace ' ',[Environment]::NewLine)
        if ($row.pid -ne $engine) { throw "$name wrong engine" }
        if ($row.stage -in 'created','initialized','released') { continue }
        $id = $row.instance
        if ($row.stage -notin 'snapshot','locked','unlocked' -or [guid]$id -eq [guid]::Empty -or
            $row.endpoint -ne $ep -or $row.mode -ne '{C18E2F7E-933D-4965-B7D1-1EEF228D2AF3}' -or
            $row.child -ne '{C9453E73-8C5C-4463-9984-AF8BAB2F5447}' -or
            $row.metadata -ne '{62DC1A93-AE24-464C-A43E-452F824C4250}' -or
            $row.v -ne '3' -or $row.generation -ne '1' -or $row.discovery -ne '0' -or
            $row.tag -ne '3' -or $row.bits -ne '32/32' -or $row.ch -ne '2' -or $row.mask -ne '3' -or
            $row.hz -ne '44100' -or $row.latency100ns -ne '0' -or $row.childErrors -ne '0') {
            throw "$name unexpected stage, identity or format"
        }
        if ($row.stage -eq 'locked') {
            if (!$control -or $probe -or $last.ContainsKey($id) -or $row.locked -ne '1') { throw "$name unexpected lock" }
            $probe = $id
            continue
        }
        # Snapshots read independent atomics. An in-flight disagreement is
        # inconclusive, never round the data into a passing observation.
        $calls = [long]$row.calls
        $frames = [long]$row.childFrames
        $signal = [long]$row.signalBlocks
        if ($calls -ne [long]$row.childCalls -or $frames -ne 441*$calls -or
            $frames -ne [long]$row.valid + [long]$row.silent -or $signal -gt $calls -or $signal -lt 0) {
            throw "$name inconsistent processing counters"
        }
        if ($last.ContainsKey($id)) {
            $dc = $calls - [long]$last[$id].calls
            $ds = $signal - [long]$last[$id].signalBlocks
            if ($dc -lt 0 -or $ds -lt 0 -or $ds -gt $dc) { throw "$name non-monotone trace" }
        }
        $last[$id] = $row
        ++$checked
        if (!$browser) { $browser = $id }
        if ($row.stage -eq 'unlocked') {
            if (!$control -or $id -ne $probe -or $finished -or $row.locked -ne '0' -or
                $calls -ne 100 -or $signal -ne 100 -or $row.valid -ne '44100') { throw "$name incorrect final control" }
            $finished = $true
        } elseif ($row.locked -ne '1') { throw "$name unlocked snapshot" }
        elseif ($id -eq $browser) {
            $samples += $row
            if ($name -eq 'paused' -or $control) {
                if ($null -eq $pausedSignal) { $pausedSignal = $signal }
                if ($signal -ne $pausedSignal) { throw "$name signal on paused stream" }
            }
        } elseif ($id -ne $probe -or $finished) { throw "$name unexpected stream" }
    }
    if ($samples.Count -ne 5 -or $finished -ne $control) { throw "$name missing snapshots or control" }
    $delta = [long]$samples[-1].calls - [long]$samples[0].calls
    $active = [long]$samples[-1].signalBlocks - [long]$samples[0].signalBlocks
    if ($name -in 'playing','resumed' -and ($delta -le 0 -or $active -le 0)) { throw "$name missing signal" }
    Write-Output "$name browser_calls_delta=$delta signal_delta=$active control=$probe"
}
if ($last.Count -ne 3) { throw 'Expected independent browser, Other and Media instances' }
Write-Output "C2_NATIVE_TRACE=PASS pid=$engine browser=$browser records=$checked"
