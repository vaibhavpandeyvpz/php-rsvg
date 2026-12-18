--TEST--
Required argument counts, interned/dynamic strings and PHP 8 null coercion stay compatible
--SKIPIF--
<?php if (!extension_loaded('rsvg')) die('skip rsvg not loaded'); ?>
--FILE--
<?php
foreach (['rsvg_convert' => 3, 'rsvg_convert_file' => 4] as $name => $required) {
    $reflection = new ReflectionFunction($name);
    var_dump($reflection->getNumberOfRequiredParameters() === $required);
    try {
        $name('<svg/>');
        echo "FAIL\n";
    } catch (ArgumentCountError $e) {
        echo "required\n";
    }
}
$svg = '<svg xmlns="http://www.w3.org/2000/svg" width="8" height="8"/>';
$src = tempnam(sys_get_temp_dir(), 'rsvg-src-');
$dest = tempnam(sys_get_temp_dir(), 'rsvg-dest-');
file_put_contents($src, $svg);
rsvg_convert($svg, 'png', '');
rsvg_convert_file($src, $dest, 'png', '');
$before = memory_get_usage(false);
$ok = true;
for ($i = 0; $i < 100; ++$i) {
    $input = substr('!' . $svg, 1);
    $format = substr('!png', 1);
    $bg = substr('!#fff', 1);
    $path = substr('!' . $src, 1);
    $outpath = substr('!' . $dest, 1);
    $result = rsvg_convert($input, $format, $bg);
    $ok = $ok && is_string($result) && $input === $svg && $format === 'png' && $bg === '#fff';
    $ok = (rsvg_convert_file($path, $outpath, $format, $bg) === true) && $ok;
    $ok = $ok && $path === $src && $outpath === $dest;
    unset($input, $format, $bg, $path, $outpath, $result);
}
var_dump($ok);
var_dump(memory_get_usage(false) - $before < 8192);
// Weak scalar null coercion (deprecated on PHP 8.1+) is not changed by the fix.
var_dump(is_string(@rsvg_convert($svg, 'png', null)));
var_dump(@rsvg_convert($svg, null, '') === false);
var_dump(@rsvg_convert(null, 'png', '') === false);
unlink($src);
unlink($dest);
?>
--EXPECT--
bool(true)
required
bool(true)
required
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
