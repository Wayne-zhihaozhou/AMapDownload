$root = "C:\0_CODE\AMapDownload"
$log = Join-Path $root "_edit_result.txt"
Set-Content -Path $log -Value "" -Encoding ASCII

function Edit-File($path, [scriptblock]$body){
  try {
    $raw = [IO.File]::ReadAllBytes($path)
    $enc = New-Object System.Text.UTF8Encoding($false)
    $text = $enc.GetString($raw)
    $hasCrlf = $text.Contains("`r`n")
    $arr = ($text.Replace("`r`n", "`n")).Split("`n")
    $arr = & $body $arr
    $result = ($arr -join "`n")
    if ($hasCrlf){ $result = $result.Replace("`n", "`r`n") }
    $wenc = New-Object System.Text.UTF8Encoding($true)
    [IO.File]::WriteAllBytes($path, $wenc.GetBytes($result))
    Add-Content $log ("OK  " + (Split-Path $path -Leaf))
  } catch {
    Add-Content $log ("ERR " + (Split-Path $path -Leaf) + " : " + $_.Exception.Message)
  }
}

Edit-File (Join-Path $root "src\task.hpp") { param($a)
  $dead = @("long allCount = 0;","long countX = 0, countY = 0;","bool needMerge = false;")
  foreach($ln in $a){
    $t = $ln.Trim()
    if ($dead -contains $t){ continue }
    if ($t -eq "long realCount = 0, allCount = 0;"){ $ln = "    long realCount = 0;" }
    $ln
  }
}

Edit-File (Join-Path $root "src\task.cpp") { param($a)
  $dead = @(
    "r.countX = (long)r.xRanges.size();",
    "r.countY = (long)r.yRanges.size();",
    "br.allCount = (br.x1 - br.x0 + 1) * (br.y1 - br.y0 + 1);",
    "inst.allCount = totalAll;",
    "inst.needMerge = (totalReal > 0);",
    "std::vector<std::string> styleList; // unused placeholder",
    "(void)styleList;",
    "std::atomic<int> nextIdx{0};"
  )
  foreach($ln in $a){
    $t = $ln.Trim()
    if ($dead -contains $t){ continue }
    if ($t -eq "long totalReal = 0, totalAll = 0; int bi = 0;"){ $ln = $ln.Replace("totalReal = 0, totalAll = 0", "totalReal = 0") }
    if ($t -eq "br.realCount = real; totalReal += real; totalAll += br.allCount;"){ $ln = $ln.Replace("; totalReal += real; totalAll += br.allCount;", "") }
    $ln
  }
}

Edit-File (Join-Path $root "src\merge.hpp") { param($a)
  $dead = @("int width() const { return m_w; }","int height() const { return m_h; }")
  foreach($ln in $a){ if ($dead -contains $ln.Trim()){ continue }; $ln }
}

Edit-File (Join-Path $root "src\provider.hpp") { param($a)
  $dead = @("int coordSystem = 0;   // 0=wgs84, 1=gcj02 (input coordinate interpretation)")
  foreach($ln in $a){ if ($dead -contains $ln.Trim()){ continue }; $ln }
}

{
  $p = Join-Path $root "src\provider.cpp"
  $raw = [IO.File]::ReadAllBytes($p)
  $enc = New-Object System.Text.UTF8Encoding($false)
  $text = $enc.GetString($raw)
  $hasCrlf = $text.Contains("`r`n")
  $text = $text.Replace('png", 1, ', 'png", ')
  if ($hasCrlf){ $text = $text.Replace("`n", "`r`n") }
  $wenc = New-Object System.Text.UTF8Encoding($true)
  [IO.File]::WriteAllBytes($p, $wenc.GetBytes($text))
  Add-Content $log ("OK  " + (Split-Path $p -Leaf))
}

Edit-File (Join-Path $root "src\img.hpp") { param($a)
  $dead = @("RgbaImage readTileMem(const std::vector<uint8_t>& data);","bool saveRaw(const std::vector<uint8_t>& data, const std::string& path);")
  foreach($ln in $a){ if ($dead -contains $ln.Trim()){ continue }; $ln }
}
