<?php
/**
 * PiezoRail — latest.php
 * Public polling endpoint for the dashboard (piezorail.online).
 *
 * Method : GET (no auth — public demo)
 * Returns: the LAST entry per node, plus a meta block:
 *          {
 *            "1":   { ...latest telemetry for node 1... },
 *            "2":   { ...latest telemetry for node 2... },
 *            "meta": { "server_time": 1748123456, "nodes": 2 }
 *          }
 *
 * CORS   : Access-Control-Allow-Origin: *
 */

header('Content-Type: application/json');
header('Access-Control-Allow-Origin: *');
header('Access-Control-Allow-Methods: GET, OPTIONS');
header('Cache-Control: no-store');

// Preflight (harmless here; api/.htaccess also handles it)
if (($_SERVER['REQUEST_METHOD'] ?? '') === 'OPTIONS') {
    http_response_code(204);
    exit;
}

$DATA_FILE = __DIR__ . '/../data/sensor_data.json';

$out = ['meta' => ['server_time' => time(), 'nodes' => 0]];

if (is_file($DATA_FILE)) {
    $fp = fopen($DATA_FILE, 'r');
    if ($fp !== false) {
        flock($fp, LOCK_SH);
        $contents = stream_get_contents($fp);
        flock($fp, LOCK_UN);
        fclose($fp);

        $store = json_decode($contents, true);
        if (is_array($store)) {
            $nodeCount = 0;
            foreach ($store as $node => $entries) {
                if (!is_array($entries) || count($entries) === 0) continue;
                $out[(string)$node] = end($entries);  // last (newest) entry
                $nodeCount++;
            }
            $out['meta']['nodes'] = $nodeCount;
        }
    }
}

echo json_encode($out);
