# Builds the user manual: pictures (with callouts) from the UI test's snapshots, then the PDF.
#
#   1. Snapshots, once per UI change (from a build folder of this version):
#        $env:SSX_SHOT_THEME = 'Fuji morning'; $env:SSX_SHOT_SCALE = '2'
#        cd E:\chopshop-manual-shots; & <build>\ChopShopUiTest_artefacts\Release\ChopShopUiTest.exe .
#   2. .\docs\manual\build-manual.ps1                 pictures + PDF
#      .\docs\manual\build-manual.ps1 -SkipPictures   PDF only
#
# Needs Node and the marked package (npm install marked@15 into -NodeModules), and Microsoft Edge.
param(
    [string]$Shots = 'E:\chopshop-manual-shots',
    [string]$NodeModules = 'E:\chopshop-tools\manual-node\node_modules',
    [string]$Edge = "${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe",
    [string]$Version = '1.13.3',
    [switch]$SkipPictures
)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
foreach ($need in @($Edge, (Join-Path $NodeModules 'marked'))) {
    if (-not (Test-Path $need)) { throw "Not found: $need (see the comment at the top of this script)" }
}

if (-not $SkipPictures) {
    if (-not (Test-Path $Shots)) { throw "No snapshots in $Shots (step 1 at the top of this script)" }
    node (Join-Path $here 'tools\annotate.cjs') (Join-Path $here 'shots.json') $Shots (Join-Path $here 'img') $Edge
    if ($LASTEXITCODE) { throw 'annotate failed' }
}

$html = Join-Path ([IO.Path]::GetTempPath()) 'SampleSlicerX-Manual.html'
$env:NODE_PATH = $NodeModules
node (Join-Path $here 'tools\build.cjs') (Join-Path $here 'SampleSlicerX-Manual.md') (Join-Path $here 'manual.css') $html
if ($LASTEXITCODE) { throw 'build failed' }

$pdf = Join-Path $here "SampleSlicerX-Manual-$Version.pdf"
Remove-Item $pdf -ErrorAction SilentlyContinue
$url = ([Uri]$html).AbsoluteUri
& $Edge --headless=new --disable-gpu --no-pdf-header-footer --virtual-time-budget=10000 "--print-to-pdf=$pdf" $url 2>$null | Out-Null
for ($i = 0; $i -lt 60 -and -not (Test-Path $pdf); $i++) { Start-Sleep -Milliseconds 500 }
if (-not (Test-Path $pdf)) { throw 'Edge wrote no PDF' }
"manual: $pdf ($([math]::Round((Get-Item $pdf).Length / 1MB, 1)) MB)"
