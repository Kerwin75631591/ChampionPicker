# Generate the multi-resolution Windows icon from the shield and lightning paths.
Add-Type -AssemblyName PresentationCore,WindowsBase
$frames = @(16,20,24,32,40,48,64,96,128,256)
$ico = [IO.BinaryWriter]::new([IO.File]::Create("$PSScriptRoot\picker.ico"))
$ico.Write([uint16]0)
$ico.Write([uint16]1)
$ico.Write([uint16]$frames.Count)
$offset = 6+16*$frames.Count
$payload = [IO.MemoryStream]::new()
function Gradient($start,$end){
 [Windows.Media.LinearGradientBrush]::new([Windows.Media.ColorConverter]::ConvertFromString($start),[Windows.Media.ColorConverter]::ConvertFromString($end),65)
}
foreach($n in $frames){
 $v=[Windows.Media.DrawingVisual]::new()
 $d=$v.RenderOpen()
 $d.PushTransform([Windows.Media.ScaleTransform]::new($n/256,$n/256))
 $d.DrawRoundedRectangle((Gradient '#A6FFE5' '#23B99F'),$null,[Windows.Rect]::new(4,4,248,248),60,60)
 $shield='M128,27 C154,45 181,54 214,59 L214,120 Q214,193 128,231 Q42,193 42,120 L42,59 C75,54 102,45 128,27 Z'
 $bolt='M142,63 L82,141 L122,141 L105,197 L178,111 L137,111 L161,63 Z'
 if($n -le 24){$bolt='M137,59 L75,144 L117,144 L101,200 L184,107 L143,107 L166,59 Z'}
 $d.DrawGeometry((Gradient '#173844' '#071521'),$null,[Windows.Media.Geometry]::Parse($shield))
 $d.DrawGeometry((Gradient '#CEFFF1' '#43F5CB'),$null,[Windows.Media.Geometry]::Parse($bolt))
 $d.Close()
 $bmp=[Windows.Media.Imaging.RenderTargetBitmap]::new($n,$n,96,96,[Windows.Media.PixelFormats]::Pbgra32)
 $bmp.Render($v)
 $png=[Windows.Media.Imaging.PngBitmapEncoder]::new()
 $png.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create($bmp))
 $buf=[IO.MemoryStream]::new()
 $png.Save($buf)
 if($n -eq 256){[IO.File]::WriteAllBytes("$PSScriptRoot\..\ui\picker.png",$buf.ToArray())}
 $ico.Write([byte]($n%256));$ico.Write([byte]($n%256));$ico.Write([uint16]0)
 $ico.Write([uint16]1);$ico.Write([uint16]32)
 $ico.Write([uint32]$buf.Length);$ico.Write([uint32]$offset)
 $buf.WriteTo($payload);$offset+=$buf.Length;$buf.Dispose()
}
$ico.Write($payload.ToArray());$ico.Dispose();$payload.Dispose()
