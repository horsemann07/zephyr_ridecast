$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$properties = Get-Content -LiteralPath (Join-Path $root 'gradle/wrapper/gradle-wrapper.properties') -Raw
if ($properties -notmatch 'gradle-([0-9]+(?:\.[0-9]+){1,2})-(?:bin|all)\.zip') { throw 'Cannot determine pinned Gradle version' }
$version = $Matches[1]
$base = "https://raw.githubusercontent.com/gradle/gradle/v$version"
$files = @('gradlew','gradlew.bat','gradle/wrapper/gradle-wrapper.jar')
foreach ($file in $files) {
    $destination = Join-Path $root $file
    if (Test-Path -LiteralPath $destination) { continue }
    New-Item -ItemType Directory -Force -Path (Split-Path $destination -Parent) | Out-Null
    Invoke-WebRequest -Uri "$base/$file" -OutFile $destination
}
Write-Host "Missing Gradle $version wrapper files restored; existing files retained."
