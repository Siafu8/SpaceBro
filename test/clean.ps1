# Убирает из корзины только то, что положили туда проверки: пути вида C:\Temp\siafu-space-test-<номер>. Остальное не трогает.
$bin = (New-Object -ComObject Shell.Application).Namespace(10); $n = 0
foreach ($i in @($bin.Items())) {
    if ($bin.GetDetailsOf($i, 1) -notmatch '^C:\\Temp\\siafu-space-test-\d+(\\|$)') { continue }
    $file = $i.Path; $name = Split-Path $file -Leaf; if ($name -notlike '$R*') { continue }
    Remove-Item -LiteralPath $file -Recurse -Force -Confirm:$false
    Remove-Item -LiteralPath (Join-Path (Split-Path $file) ('$I' + $name.Substring(2))) -Force -Confirm:$false; $n++
}
"из корзины убрано своих: $n"
