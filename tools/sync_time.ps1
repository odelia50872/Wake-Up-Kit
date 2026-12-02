# sync_time.ps1 - sends the computer's current time to the Wake-up Station.
# Usage (PowerShell):  .\sync_time.ps1            (uses COM3)
#                      .\sync_time.ps1 -Port COM5
# Close the Arduino Serial Monitor first - only one program can use the port.
param([string]$Port = "COM3")

$serial = New-Object System.IO.Ports.SerialPort $Port, 9600
$serial.Open()
Start-Sleep -Seconds 2          # opening the port resets the board - wait until it is ready
$command = "TIME " + (Get-Date -Format "HH:mm:ss")
$serial.WriteLine($command)
Start-Sleep -Milliseconds 300
Write-Host "Sent: $command"
Write-Host $serial.ReadExisting()
$serial.Close()
