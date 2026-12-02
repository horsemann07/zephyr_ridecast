$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$base = 'https://raw.githubusercontent.com/gradle/gradle/v8.9.0'
$files = @('gradlew','gradlew.bat','gradle/wrapper/gradle-wrapper.jar')
foreach ($file in $files) {
    $destination = Join-Path $root $file
    New-Item -ItemType Directory -Force -Path (Split-Path $destination -Parent) | Out-Null
    Invoke-WebRequest -Uri "$base/$file" -OutFile $destination
}
Write-Host 'Gradle 8.9 wrapper files retrieved from the official Gradle repository.'
