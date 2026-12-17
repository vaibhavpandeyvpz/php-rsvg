--TEST--
Both APIs reject invalid inputs and file errors, including Linux write failures where available
--SKIPIF--
<?php if (!extension_loaded('rsvg')) die('skip rsvg not loaded'); ?>
--FILE--
<?php
$valid = '<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16"><rect width="8" height="8"/></svg>';
$src = tempnam(sys_get_temp_dir(), 'rsvg-src-');
$dest = tempnam(sys_get_temp_dir(), 'rsvg-dest-');
$bad = ['', '<svg>', 'not SVG'];
$ok = true;
for ($i = 0; $i < 30; ++$i) {
    foreach (['png', 'pdf', 'eps', 'svg'] as $format) {
        foreach ($bad as $svg) {
            file_put_contents($src, $svg);
            $ok = (rsvg_convert($svg, $format, '') === false) && $ok;
            $ok = (rsvg_convert_file($src, $dest, $format, '') === false) && $ok;
        }
        file_put_contents($src, $valid);
        $ok = (rsvg_convert_file($src . '.missing', $dest, $format, '') === false) && $ok;
        $ok = (rsvg_convert_file(__DIR__, $dest, $format, '') === false) && $ok;
        $ok = (rsvg_convert_file($src, $dest . '/missing', $format, '') === false) && $ok;
        $ok = (rsvg_convert_file($src, __DIR__, $format, '') === false) && $ok;
        $ok = (rsvg_convert_file($src . "\0ignored", $dest, $format, '') === false) && $ok;
        $ok = (rsvg_convert_file($src, $dest . "\0ignored", $format, '') === false) && $ok;
    }
    $ok = (rsvg_convert($valid, 'unsupported', '') === false) && $ok;
    $ok = (rsvg_convert_file($src, $dest, 'unsupported', '') === false) && $ok;
}
// A zero-size PNG cannot be encoded; do not report a successful empty output.
$zero = '<svg xmlns="http://www.w3.org/2000/svg" width="0" height="0"/>';
file_put_contents($src, $zero);
$ok = (rsvg_convert($zero, 'png', '') === false) && $ok;
$ok = (rsvg_convert_file($src, $dest, 'png', '') === false) && $ok;
file_put_contents($src, $valid);
// Exercise permission failures unless the current user can bypass permissions.
chmod($dest, 0400);
clearstatcache(true, $dest);
if (!is_writable($dest)) {
    foreach (['png', 'pdf', 'eps', 'svg'] as $format) {
        $ok = (rsvg_convert_file($src, $dest, $format, '') === false) && $ok;
    }
}
chmod($dest, 0600);
// Buffered failures may appear only when the vector surface is finished or the file is flushed.
if (PHP_OS_FAMILY === 'Linux' && is_writable('/dev/full')) {
    foreach (['png', 'pdf', 'eps', 'svg'] as $format) {
        for ($i = 0; $i < 50; ++$i) {
            $ok = (rsvg_convert_file($src, '/dev/full', $format, '') === false) && $ok;
        }
    }
}
var_dump($ok);
var_dump(is_string(rsvg_convert($valid, 'png', '')));
unlink($src);
unlink($dest);
?>
--EXPECT--
bool(true)
bool(true)
