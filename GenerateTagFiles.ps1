<#
.SYNOPSIS
    Generates ctags JSON tag files for C++ source files.

.DESCRIPTION
    Recursively scans a directory for *.cc and *.h files and generates
    ctags JSON output for each file. Output filenames include a hash
    of the source directory path to avoid collisions.

.PARAMETER SourceDirectory
    The directory containing *.cc and *.h source files to process.

.PARAMETER OutputDirectory
    The directory where tag files will be generated.

.PARAMETER CtagsPath
    Path to ctags.exe. Defaults to .\ctags.exe in the script's directory.

.EXAMPLE
    .\GenerateTagFiles.ps1 -SourceDirectory D:\cs\src -OutputDirectory D:\tags
#>

param(
    [Parameter(Mandatory = $true)]
    [string]$SourceDirectory,

    [Parameter(Mandatory = $true)]
    [string]$OutputDirectory,

    [Parameter(Mandatory = $false)]
    [string]$CtagsPath = $null
)

# Start timing
$stopwatch = [System.Diagnostics.Stopwatch]::StartNew()

# If CtagsPath not specified, look for ctags.exe in the script's directory
if (-not $CtagsPath) {
    $CtagsPath = Join-Path $PSScriptRoot "ctags.exe"
}

# Validate ctags.exe exists
if (-not (Test-Path $CtagsPath)) {
    Write-Error "ctags.exe not found at: $CtagsPath"
    exit 1
}

# Validate source directory exists
if (-not (Test-Path $SourceDirectory -PathType Container)) {
    Write-Error "Source directory not found: $SourceDirectory"
    exit 1
}

# Create output directory if it doesn't exist
if (-not (Test-Path $OutputDirectory -PathType Container)) {
    New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null
    Write-Host "Created output directory: $OutputDirectory"
}

# Function to compute SHA1 hash of a string and return first 12 hex characters
function Get-DirectoryHash {
    param([string]$Path)
    
    $sha1 = [System.Security.Cryptography.SHA1]::Create()
    $bytes = [System.Text.Encoding]::UTF8.GetBytes($Path)
    $hashBytes = $sha1.ComputeHash($bytes)
    $hashString = [BitConverter]::ToString($hashBytes) -replace '-', ''
    return $hashString.Substring(0, 12)
}

# Get all *.cc and *.h files recursively
$sourceFiles = Get-ChildItem -Path $SourceDirectory -Recurse -Include "*.cc", "*.h" -File

$totalFiles = $sourceFiles.Count
$processedFiles = 0
$failedFiles = 0

Write-Host "Found $totalFiles source files to process"
Write-Host ""

foreach ($file in $sourceFiles) {
    $processedFiles++
    
    # Get the directory path and compute its hash
    $dirPath = $file.DirectoryName
    $dirHash = Get-DirectoryHash -Path $dirPath
    
    # Generate output filename: filename.ext.HASH.tags
    $outputFileName = "$($file.Name).$dirHash.tags"
    $outputPath = Join-Path $OutputDirectory $outputFileName
    
    Write-Host "[$processedFiles/$totalFiles] Processing: $($file.FullName)"
    Write-Host "             Output: $outputFileName"
    
    # Run ctags
    $ctagsArgs = @(
        "--output-format=json",
        "--fields=+cneNZKS",
        '--kinds-all="*"',
        "-o", $outputPath,
        $file.FullName
    )
    
    try {
        & $CtagsPath $ctagsArgs 2>&1 | Out-Null
        if ($LASTEXITCODE -ne 0) {
            Write-Warning "ctags returned exit code $LASTEXITCODE for: $($file.FullName)"
            $failedFiles++
        }
    }
    catch {
        Write-Warning "Failed to process: $($file.FullName) - $_"
        $failedFiles++
    }
}

$stopwatch.Stop()
$elapsed = $stopwatch.Elapsed

Write-Host ""
Write-Host "=========================================="
Write-Host "Processing complete!"
Write-Host "  Total files:     $totalFiles"
Write-Host "  Successful:      $($totalFiles - $failedFiles)"
Write-Host "  Failed:          $failedFiles"
Write-Host "  Output directory: $OutputDirectory"
Write-Host "  Elapsed time:    $($elapsed.ToString('hh\:mm\:ss\.fff'))"
Write-Host "=========================================="
