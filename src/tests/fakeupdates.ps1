<#
A small stand-in for the YLoader website, to see the update window without
publishing anything. It listens only on this computer, and shows every request
it gets. It offers a beta, 6.1.9.1, and a final version, 6.1.1.

Start it in a PowerShell window:

  powershell -ExecutionPolicy Bypass -File fakeupdates.ps1

Then start YLoader from another window with:

  yloader.exe --altupdatehost http://localhost:8081

To offer other versions, use a file in the format described in Updater.h:

  powershell -ExecutionPolicy Bypass -File fakeupdates.ps1 -File updates.json

Press Ctrl+C to stop it.
#>
param([int]$Port = 8081, [string]$File = '')

$versions = @'
{
  "versions": [
    {
      "version": "6.1.9.1",
      "beta": true,
      "title": "6.2 Beta 1",
      "release_date": "2027-03-01T12:00:00",
      "description": "A made up beta version, only for testing the update window.",
      "update_url": "https://www.yloader.com/dload/"
    },
    {
      "version": "6.1.1",
      "beta": false,
      "release_date": "2027-02-01T12:00:00",
      "description": "A made up final version, only for testing the update window.",
      "update_url": "https://www.yloader.com/dload/"
    }
  ]
}
'@

$listener = New-Object System.Net.Sockets.TcpListener ([System.Net.IPAddress]::Loopback, $Port)
$listener.Start()
Write-Host "Listening on localhost:$Port"

try {
  while ($true) {
    # checking first keeps Ctrl+C working
    if (-not $listener.Pending()) { Start-Sleep -Milliseconds 10; continue }

    $client = $listener.AcceptTcpClient()
    try {
      $client.ReceiveTimeout = 2000
      $stream = $client.GetStream()
      $reader = New-Object System.IO.StreamReader $stream
      $request = $reader.ReadLine()
      while ($reader.ReadLine()) { }

      # read every time, so that the file can be changed while this runs
      $text = if ($File) { Get-Content -Raw -Encoding UTF8 $File } else { $versions }
      $body = [System.Text.Encoding]::UTF8.GetBytes($text)
      $header = [System.Text.Encoding]::ASCII.GetBytes("HTTP/1.1 200 OK`r`nContent-Length: $($body.Length)`r`nConnection: close`r`n`r`n")
      $stream.Write($header, 0, $header.Length)
      $stream.Write($body, 0, $body.Length)

      Write-Host ("{0:HH:mm:ss}  {1}" -f (Get-Date), $request)
    }
    catch { Write-Host "Request failed: $_" }
    finally { $client.Close() }
  }
}
finally { $listener.Stop() }
