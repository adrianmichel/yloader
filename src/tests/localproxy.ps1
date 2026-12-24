<#
A small proxy server, to test the proxy settings of YLoader. It listens only on
this computer, passes the requests on to the real server, and shows each
connection.

Start it in a PowerShell window:

  powershell -ExecutionPolicy Bypass -File localproxy.ps1

Then set the proxy address to localhost:8118 in the General Preferences of
YLoader, and download. To also test the user name and password:

  powershell -ExecutionPolicy Bypass -File localproxy.ps1 -User me -Password test

Don't use a real password. It handles only https servers, such as Yahoo.
Press Ctrl+C to stop it.
#>
param([int]$Port = 8118, [string]$User = '', [string]$Password = '')

$expected = 'Basic ' + [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes("${User}:$Password"))

$listener = New-Object System.Net.Sockets.TcpListener ([System.Net.IPAddress]::Loopback, $Port)
$listener.Start()
Write-Host "Proxy listening on localhost:$Port"

function Show-Connection($target, $result) {
  Write-Host ("{0:HH:mm:ss}  {1}  {2}" -f (Get-Date), $target, $result)
}

function Send-Answer($client, $answer) {
  [void]$client.Client.Send([Text.Encoding]::ASCII.GetBytes("HTTP/1.1 $answer`r`n`r`n"))
}

# reads the request, and returns a connection to the server, or nothing
function Connect-Server($client) {
  $client.ReceiveTimeout = 2000
  $stream = $client.GetStream()
  $text = ''
  while (-not $text.EndsWith("`r`n`r`n")) {
    $byte = $stream.ReadByte()
    if ($byte -lt 0) { return }
    $text += [char]$byte
  }

  if ($text -notmatch '^CONNECT ([^: ]+):(\d+) ') {
    Show-Connection $text.Split("`r")[0] 'refused, not https'
    Send-Answer $client "501 Not Implemented`r`nConnection: close"
    return
  }
  $server, $serverPort = $Matches[1], [int]$Matches[2]
  $target = "${server}:$serverPort"

  if ($User) {
    $sent = if ($text -match '(?m)^Proxy-Authorization: (.*)\r$') { $Matches[1] } else { '' }
    if ($sent -cne $expected) {
      Show-Connection $target 'refused, wrong or missing user name or password'
      Send-Answer $client "407 Proxy Authentication Required`r`nProxy-Authenticate: Basic realm=`"test`"`r`nContent-Length: 0`r`nConnection: close"
      return
    }
  }

  $connection = New-Object System.Net.Sockets.TcpClient $server, $serverPort
  Send-Answer $client '200 Connection established'
  Show-Connection $target $(if ($User) { 'connected, user name and password are right' } else { 'connected' })
  return $connection
}

$buffer = New-Object byte[] 65536
# passes on what was received, returns false if the connection was closed
function Copy-Data($from, $to) {
  if (-not $from.Client.Poll(0, [System.Net.Sockets.SelectMode]::SelectRead)) { return $true }
  $size = $from.Client.Receive($buffer)
  if ($size -eq 0) { return $false }
  $to.GetStream().Write($buffer, 0, $size)
  return $true
}

$tunnels = New-Object System.Collections.ArrayList
try {
  while ($true) {
    if ($listener.Pending()) {
      $client = $listener.AcceptTcpClient()
      $server = $null
      try { $server = Connect-Server $client }
      catch { Write-Host "Connection failed: $_" }
      if ($server) { [void]$tunnels.Add(@($client, $server)) } else { $client.Close() }
    }

    foreach ($tunnel in @($tunnels)) {
      $open = $false
      try { $open = (Copy-Data $tunnel[0] $tunnel[1]) -and (Copy-Data $tunnel[1] $tunnel[0]) }
      catch { }
      if (-not $open) {
        $tunnel[0].Close()
        $tunnel[1].Close()
        $tunnels.Remove($tunnel)
      }
    }
    Start-Sleep -Milliseconds 5
  }
}
finally { $listener.Stop() }
