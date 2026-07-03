Write-Host "========================================"
Write-Host "Windows Server Live Streaming Setup"
Write-Host "========================================"

# 1. Install required features
Write-Host "1. Installing Windows Features..."
Install-WindowsFeature -Name Web-Server, Web-Mgmt-Tools

# 2. Install FFmpeg
Write-Host "2. Installing FFmpeg..."
$ffmpegUrl = "https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip"
$ffmpegZip = "$env:TEMP\ffmpeg.zip"
$ffmpegDir = "C:\ffmpeg"

Invoke-WebRequest -Uri $ffmpegUrl -OutFile $ffmpegZip
Expand-Archive -Path $ffmpegZip -DestinationPath $ffmpegDir -Force

# Add FFmpeg to PATH
$envPath = [Environment]::GetEnvironmentVariable("Path", "Machine")
[Environment]::SetEnvironmentVariable("Path", "$envPath;C:\ffmpeg\bin", "Machine")

# 3. Create directory structure
Write-Host "3. Creating directories..."
New-Item -ItemType Directory -Force -Path "C:\live-stream-server"
New-Item -ItemType Directory -Force -Path "C:\live-stream-server\live"

# 4. Install Visual Studio Redistributable
Write-Host "4. Installing Visual Studio Redistributable..."
$vcRedistUrl = "https://aka.ms/vs/17/release/vc_redist.x64.exe"
$vcRedist = "$env:TEMP\vc_redist.x64.exe"
Invoke-WebRequest -Uri $vcRedistUrl -OutFile $vcRedist
Start-Process -FilePath $vcRedist -ArgumentList "/quiet /norestart" -Wait

# 5. Open firewall port
Write-Host "5. Configuring firewall..."
New-NetFirewallRule -DisplayName "Live Streaming Server" `
    -Direction Inbound -Protocol TCP -LocalPort 3008 -Action Allow

Write-Host "========================================"
Write-Host "Setup complete!"
Write-Host "Please restart the server or log off/on"
Write-Host "========================================"