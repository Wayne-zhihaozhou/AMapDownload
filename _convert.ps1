$root = "C:\0_CODE\AMapDownload"
$log = Join-Path $root "_conv_result.txt"
Set-Content -Path $log -Value "" -Encoding ASCII

function Test-ValidUtf8([byte[]]$b){
  $i = 0; $n = $b.Length
  while ($i -lt $n){
    $c = $b[$i]
    if ($c -lt 0x80){ $i++; continue }
    elseif ($c -ge 0xC2 -and $c -le 0xDF){
      if ($i+1 -ge $n){ return $false }
      if (($b[$i+1] -band 0xC0) -ne 0x80){ return $false }
      $i += 2
    }
    elseif ($c -ge 0xE0 -and $c -le 0xEF){
      if ($i+2 -ge $n){ return $false }
      if (($b[$i+1] -band 0xC0) -ne 0x80){ return $false }
      if (($b[$i+2] -band 0xC0) -ne 0x80){ return $false }
      $i += 3
    }
    elseif ($c -ge 0xF0 -and $c -le 0xF4){
      if ($i+3 -ge $n){ return $false }
      if (($b[$i+1] -band 0xC0) -ne 0x80){ return $false }
      if (($b[$i+2] -band 0xC0) -ne 0x80){ return $false }
      if (($b[$i+3] -band 0xC0) -ne 0x80){ return $false }
      $i += 4
    } else { return $false }
  }
  return $true
}

foreach($f in (Get-ChildItem (Join-Path $root "src\*.cpp"), (Join-Path $root "src\*.hpp"))){
  try {
    $bytes = [IO.File]::ReadAllBytes($f.FullName)
    $hasBom = ($bytes.Length -ge 3 -and $bytes[0] -eq 239 -and $bytes[1] -eq 187 -and $bytes[2] -eq 191)
    if ($hasBom){ $data = $bytes[3..($bytes.Length-1)] } else { $data = $bytes }
    if (Test-ValidUtf8 $data){
      $dec = "UTF8"
      $out = [byte[]]@(239,187,191) + $data
    } else {
      $dec = "GBK->UTF8"
      $gbk = [Text.Encoding]::GetEncoding(936)
      $text = $gbk.GetString($data)
      $out = [Text.UTF8Encoding]::new($true).GetBytes($text)
    }
    [IO.File]::WriteAllBytes($f.FullName, $out)
    Add-Content $log ($f.Name + " : " + $dec)
  } catch {
    Add-Content $log ($f.Name + " : EXCEPTION " + $_.Exception.Message)
  }
}
