param([string]$Text)
$ErrorActionPreference="Stop"
if(!$Text){$Text=Read-Host "RePager message"}
$Text=$Text.Trim()
$OutputEncoding=[Text.UTF8Encoding]::new($false)
if(!$Text -or $Text -match '[\x00-\x1F]' -or ($Text -replace '[\uD800-\uDBFF][\uDC00-\uDFFF]','X').Length -gt 64){throw "Use 1-64 characters, single line"}
$Text | ssh -o BatchMode=yes repager-host "sudo -n -u repager /opt/repager/server.py send"
exit $LASTEXITCODE
