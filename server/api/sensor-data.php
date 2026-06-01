<?php
/**
 * PiezoRail — sensor-data.php
 * Accepts telemetry POSTs from the ESP32-S3 receiver (cloudPostJSON()).
 *
 * Method : POST
 * Auth   : HTTP Basic  (admin:piezorail2024)
 * Body   : application/json — one telemetry object (same fields as the
 *          WebSocket/MQTT payload):
 *          { node, boot, ax_m, ay_m, az_m, gx, gy, gz, ax_a, ay_a, az_a,
 *            temp, vcap, amp_m, amp_a, anom, abits, why, status, rssi,
 *            pkts, lost, ts, ... }
 *
 * Storage: data/sensor_data.json
 *          { "<node>": [ {entry}, {entry}, ... ], ... }   (max 500/node, FIFO)
 *
 * Returns: 200 {"status":"ok"}      on success
 *          400 {"error":"bad json"} on malformed body
 *          401 {"error":"unauthorized"} on auth failure
 *          405 {"error":"method not allowed"} on non-POST
 */

header('Content-Type: application/json');

// ── Config ────────────────────────────────────────────────────────
const AUTH_USER  = 'admin';
const AUTH_PASS  = 'piezorail2024';
const MAX_PER_NODE = 500;
$DATA_DIR  = __DIR__ . '/../data';
$DATA_FILE = $DATA_DIR . '/sensor_data.json';

// ── Method guard ──────────────────────────────────────────────────
if (($_SERVER['REQUEST_METHOD'] ?? '') !== 'POST') {
    http_response_code(405);
    echo json_encode(['error' => 'method not allowed']);
    exit;
}

// ── Basic Auth ────────────────────────────────────────────────────
// Some cPanel/CGI setups strip PHP_AUTH_USER; fall back to the raw header.
$user = $_SERVER['PHP_AUTH_USER'] ?? null;
$pass = $_SERVER['PHP_AUTH_PW']   ?? null;

if ($user === null) {
    $hdr = $_SERVER['HTTP_AUTHORIZATION']
        ?? $_SERVER['REDIRECT_HTTP_AUTHORIZATION']
        ?? '';
    if (stripos($hdr, 'Basic ') === 0) {
        $decoded = base64_decode(substr($hdr, 6));
        if ($decoded !== false && strpos($decoded, ':') !== false) {
            list($user, $pass) = explode(':', $decoded, 2);
        }
    }
}

if (!hash_equals(AUTH_USER, (string)$user) || !hash_equals(AUTH_PASS, (string)$pass)) {
    http_response_code(401);
    header('WWW-Authenticate: Basic realm="PiezoRail"');
    echo json_encode(['error' => 'unauthorized']);
    exit;
}

// ── Decode body ───────────────────────────────────────────────────
$raw = file_get_contents('php://input');
$entry = json_decode($raw, true);

if (!is_array($entry) || !isset($entry['node'])) {
    http_response_code(400);
    echo json_encode(['error' => 'bad json']);
    exit;
}

// Node key as string ("1", "2", ...) — matches latest.php output.
$node = (string)(int)$entry['node'];

// Stamp server receive time (seconds) for "last seen" on the dashboard.
$entry['srv_ts'] = time();

// ── Load → append → trim → save (with file lock) ──────────────────
if (!is_dir($DATA_DIR)) {
    @mkdir($DATA_DIR, 0755, true);
}

$fp = fopen($DATA_FILE, 'c+');
if ($fp === false) {
    http_response_code(500);
    echo json_encode(['error' => 'storage unavailable']);
    exit;
}

flock($fp, LOCK_EX);

$contents = stream_get_contents($fp);
$store = json_decode($contents, true);
if (!is_array($store)) $store = [];

if (!isset($store[$node]) || !is_array($store[$node])) {
    $store[$node] = [];
}

$store[$node][] = $entry;

// FIFO rolling window — keep newest MAX_PER_NODE entries.
$count = count($store[$node]);
if ($count > MAX_PER_NODE) {
    $store[$node] = array_slice($store[$node], $count - MAX_PER_NODE);
}

ftruncate($fp, 0);
rewind($fp);
fwrite($fp, json_encode($store));
fflush($fp);
flock($fp, LOCK_UN);
fclose($fp);

http_response_code(200);
echo json_encode(['status' => 'ok']);
