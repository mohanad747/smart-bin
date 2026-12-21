<?php
// =====================================================================
// Test mode: the operator makes the REAL bin act as if it saw a fire
// (buzzer ON, lid locked; the fire ball only drops if the operator ticked it) or a gas leak (fan ON), from the Simulator page.
// The command is stored on the bin row (test_mode / test_until) and the
// ESP32 picks it up from the ingest reply or from api/device_poll.php.
// =====================================================================

const TEST_MIN_S = 5;
const TEST_MAX_S = 120;

// false = a test from the Simulator page looks like a real hazard in the messages and on
// the dashboard (for the demo). true = it is marked TEST again. The database always keeps
// is_test, so we can still tell our tests from real events.
const SHOW_TEST_LABELS = false;
const TEST_NOTE = 'Test from the Simulator page';

// Events as the dashboard gets them: without the test mark when labels are off
function hide_test_marks(array $events): array
{
    if (SHOW_TEST_LABELS) return $events;
    return array_map(function ($e) {
        $e['is_test'] = 0;
        if (($e['note'] ?? null) === TEST_NOTE) $e['note'] = null;
        return $e;
    }, $events);
}

// The running test of a bin, or null. Expired tests are cleared here.
//   ['mode' => 'FIRE'|'VAPOUR', 'seconds_left' => 23, 'by' => 'admin', 'drop_ball' => false]
function current_test(mysqli $conn, string $bin_id): ?array
{
    $row = db_one($conn,
        'SELECT test_mode, test_by, test_drop_ball, TIMESTAMPDIFF(SECOND, NOW(), test_until) AS left_s
         FROM bins WHERE bin_id = ?', 's', [$bin_id]);
    if ($row === null || $row['test_mode'] === null) {
        return null;
    }
    $left = (int)$row['left_s'];
    if ($left <= 0) {
        db_exec($conn, 'UPDATE bins SET test_mode = NULL, test_until = NULL, test_by = NULL, test_drop_ball = 0
                        WHERE bin_id = ?', 's', [$bin_id]);
        return null;
    }
    return ['mode' => $row['test_mode'], 'seconds_left' => $left, 'by' => $row['test_by'],
            'drop_ball' => (bool)$row['test_drop_ball']];
}

// What the ESP32 gets in its reply: {"mode":"FIRE","seconds_left":23,"drop_ball":false} or null
function test_for_device(?array $test): ?array
{
    return $test === null ? null : ['mode' => $test['mode'], 'seconds_left' => $test['seconds_left'],
                                      'drop_ball' => $test['drop_ball']];
}
