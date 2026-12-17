--TEST--
Both conversion APIs preserve binary output, dimensions and background options in every format
--SKIPIF--
<?php if (!extension_loaded('rsvg')) die('skip rsvg not loaded'); ?>
--FILE--
<?php
$src = tempnam(sys_get_temp_dir(), 'rsvg-src-');
$dest = tempnam(sys_get_temp_dir(), 'rsvg-dest-');
$svg = '<svg xmlns="http://www.w3.org/2000/svg" width="48" height="32" viewBox="0 0 24 16"><rect x="2" y="2" width="12" height="8" fill="red"/></svg>';
file_put_contents($src, $svg);
foreach (['png', 'pdf', 'eps', 'svg'] as $format) {
    foreach (['', '#ffffff', '#12abef', '#abc'] as $bg) {
        $output = rsvg_convert($svg, $format, $bg);
        $ok = is_string($output) && strlen($output) > 50;
        $ok = (rsvg_convert_file($src, $dest, $format, $bg) === true) && $ok;
        $file = file_get_contents($dest);
        foreach ([$output, $file] as $data) {
            if ($format === 'png') {
                $info = getimagesizefromstring($data);
                $ok = $ok && substr($data, 0, 8) === "\x89PNG\r\n\x1a\n";
                $ok = $ok && $info[0] === 48 && $info[1] === 32;
                $ok = $ok && ord($data[25]) === ($bg === '' ? 6 : 2);
            } elseif ($format === 'pdf') {
                $ok = $ok && strpos($data, '%PDF-') === 0 && strpos($data, '%%EOF') !== false;
                $ok = $ok && strpos($data, 'startxref') !== false;
            } elseif ($format === 'eps') {
                $ok = $ok && strpos($data, '%!PS-Adobe-') === 0 && strpos($data, '%%EOF') !== false;
                $ok = $ok && preg_match('/%%DocumentMedia: [^\r\n]+ 48 32 0/', $data);
            } else {
                $ok = $ok && strpos($data, '<svg ') !== false && strpos($data, '</svg>') !== false;
                $ok = $ok && strpos($data, 'viewBox="0 0 48 32"') !== false;
            }
        }
        echo "$format ", ($bg === '' ? 'transparent' : $bg), ': ', $ok ? 'ok' : 'FAIL', "\n";
        unset($output, $file, $data);
    }
}
// Preserve vector pages accepted upstream without imposing raster or positive-size limits.
foreach (['large' => [30000, 20000], 'zero' => [0, 0]] as $name => $dimensions) {
    $svg = sprintf('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d"><rect width="8" height="8" fill="red"/></svg>', $dimensions[0], $dimensions[1]);
    file_put_contents($src, $svg);
    foreach (['pdf', 'eps', 'svg'] as $format) {
        $output = rsvg_convert($svg, $format, '');
        $ok = is_string($output) && strlen($output) > 50;
        $ok = (rsvg_convert_file($src, $dest, $format, '') === true) && $ok;
        $ok = strlen(file_get_contents($dest)) > 50 && $ok;
        echo "$format $name vector: ", $ok ? 'ok' : 'FAIL', "\n";
        unset($output);
    }
}
unlink($src);
unlink($dest);
?>
--EXPECT--
png transparent: ok
png #ffffff: ok
png #12abef: ok
png #abc: ok
pdf transparent: ok
pdf #ffffff: ok
pdf #12abef: ok
pdf #abc: ok
eps transparent: ok
eps #ffffff: ok
eps #12abef: ok
eps #abc: ok
svg transparent: ok
svg #ffffff: ok
svg #12abef: ok
svg #abc: ok
pdf large vector: ok
eps large vector: ok
svg large vector: ok
pdf zero vector: ok
eps zero vector: ok
svg zero vector: ok
