$serviceName = "LiveStreamServer"
$servicePath = "C:\live-stream-server\build\Release\live-stream-server.exe"

# Create service
New-Service -Name $serviceName `
    -BinaryPathName $servicePath `
    -DisplayName "Live Streaming Server" `
    -Description "C++ Live Streaming Server for Windows" `
    -StartupType Automatic

# Start service
Start-Service -Name $serviceName

Write-Host "Service installed and started successfully!"
Write-Host "Check status: Get-Service $serviceName"