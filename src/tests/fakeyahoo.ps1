<#
A small stand-in for Yahoo, to see what YLoader does when Yahoo refuses
requests. It listens only on this computer, and shows every request it gets.

Start it in a PowerShell window:

  powershell -ExecutionPolicy Bypass -File fakeyahoo.ps1

Then start a Debug build of YLoader from another window, with this set first
(Release builds always use Yahoo):

  $env:YLOADER_TEST_SERVER = "localhost:8080"

The symbols ERR401, ERR404, ERR429 and ERR500 always get that error. Any other
symbol gets one made up bar, for the last day asked for. During the first
-Seconds seconds after the first request, everything gets the error in -Status
instead. For example, to refuse everything for 20 seconds and then recover:

  powershell -ExecutionPolicy Bypass -File fakeyahoo.ps1 -Status 429 -Seconds 20

Press Ctrl+C to stop it.
#>
param([int]$Port = 8080, [int]$Status = 429, [int]$Seconds = 0)

$reasons = @{ 200 = 'OK'; 401 = 'Unauthorized'; 404 = 'Not Found'; 429 = 'Too Many Requests'; 500 = 'Internal Server Error' }
$bar = '{"chart":{"result":[{"timestamp":[TIMESTAMP],"indicators":{"quote":[{"open":[99],"high":[102],"low":[98],"close":[100],"volume":[5000]}],"adjclose":[{"adjclose":[100]}]}}],"error":null}}'

$listener = New-Object System.Net.Sockets.TcpListener ([System.Net.IPAddress]::Loopback, $Port)
$listener.Start()
Write-Host "Listening on localhost:$Port"

$first = $null
$count = 0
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
      $agent = ''
      while ($line = $reader.ReadLine()) {
        if ($line -like 'User-Agent:*') { $agent = $line.Substring(11).Trim() }
      }

      if ($request -notmatch '/chart/([^?]*)\?period1=[-\d]+&period2=(\d+)') { continue }
      $symbol = [Uri]::UnescapeDataString($Matches[1])
      # YLoader asks up to the end of the day, 9 hours before is still that day
      $timestamp = [long]$Matches[2] - 9 * 3600
      if (-not $first) { $first = Get-Date }

      if ($symbol -match '^ERR(401|404|429|500)$') { $code = [int]$Matches[1] }
      elseif (((Get-Date) - $first).TotalSeconds -lt $Seconds) { $code = $Status }
      else { $code = 200 }

      $body = if ($code -eq 200) { $bar.Replace('TIMESTAMP', $timestamp) } else { $reasons[$code] }
      $answer = "HTTP/1.1 $code $($reasons[$code])`r`nContent-Length: $($body.Length)`r`nConnection: close`r`n`r`n$body"
      $bytes = [System.Text.Encoding]::ASCII.GetBytes($answer)
      $stream.Write($bytes, 0, $bytes.Length)

      $count++
      Write-Host ("{0,4}  {1:HH:mm:ss.f}  {2,-8} {3}  browser name: {4}" -f $count, (Get-Date), $symbol, $code, $agent)
    }
    catch { Write-Host "Request failed: $_" }
    finally { $client.Close() }
  }
}
finally { $listener.Stop() }
