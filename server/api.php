<?php
header('Content-Type: application/json');

date_default_timezone_set('Europe/Warsaw');

$file = __DIR__ . '/dane.json';

// --- 1. INICJALIZACJA BAZY (DANE.JSON) ---
if (!file_exists($file)) {
    $defaultData = [
        "pojemnik_gramy" => 500,
        "waga_w_misce" => 0,
        "komenda_do_wykonania" => 0, // 0 = nic, >0 = wydaj g, -1 = dzwiek, -2 = zmierz, -3 = tara
        "ostatnia_data_resetu" => date('Y-m-d'),
        "harmonogram" => [
            ["godzina" => "08:00", "porcja" => 30, "wydano" => false],
            ["godzina" => "16:00", "porcja" => 30, "wydano" => false],
            ["godzina" => "20:00", "porcja" => 40, "wydano" => false]
        ]
    ];
    file_put_contents($file, json_encode($defaultData, JSON_PRETTY_PRINT));
}

$data = json_decode(file_get_contents($file), true);
$dzis = date('Y-m-d');
$terazGodzinaMinuta = date('H:i');

// --- 2. AUTOMATYCZNY RESET FLAG "WYDANO" O PÓŁNOCY ---
if (($data['ostatnia_data_resetu'] ?? '') !== $dzis) {
    if (isset($data['harmonogram']) && is_array($data['harmonogram'])) {
        foreach ($data['harmonogram'] as &$pozycja) {
            $pozycja['wydano'] = false;
        }
        unset($pozycja);
    }
    $data['ostatnia_data_resetu'] = $dzis;
    file_put_contents($file, json_encode($data, JSON_PRETTY_PRINT));
}

// --- 3. LOGIKA HARMONOGRAMU ---
if (($data['komenda_do_wykonania'] ?? 0) == 0 && !empty($data['harmonogram']) && is_array($data['harmonogram'])) {
    $zapiszZmiany = false;

    foreach ($data['harmonogram'] as &$pozycja) {
        $godzinaHarmonogramu = $pozycja['godzina'];
        $czyWydano = $pozycja['wydano'] ?? false;

        if ($terazGodzinaMinuta === $godzinaHarmonogramu && $czyWydano === false) {
            $porcja = floatval($pozycja['porcja']);
            $data['komenda_do_wykonania'] = $porcja;
            $pozycja['wydano'] = true; 
            $data['pojemnik_gramy'] = max(0, floatval($data['pojemnik_gramy']) - $porcja);
            $zapiszZmiany = true;
            break;
        }
    }
    unset($pozycja);

    if ($zapiszZmiany) {
        file_put_contents($file, json_encode($data, JSON_PRETTY_PRINT));
    }
}

// --- 4. OBSŁUGA ZAPYTAŃ POST ---
if ($_SERVER['REQUEST_METHOD'] === 'POST') {
    $input = json_decode(file_get_contents('php://input'), true);

    // A. Zmiana wagi w pojemniku
    if (isset($input['ustaw_pojemnik'])) {
        $data['pojemnik_gramy'] = floatval($input['ustaw_pojemnik']);
    }

    // B. Ręczne wydanie karmy
    if (isset($input['wydaj_teraz'])) {
        $porcja = floatval($input['wydaj_teraz']);
        $data['komenda_do_wykonania'] = $porcja;
        $data['pojemnik_gramy'] = max(0, floatval($data['pojemnik_gramy']) - $porcja);
    }

    // C. Przycisk samego dźwięku
    if (isset($input['zagraj_dzwiek']) && $input['zagraj_dzwiek'] === true) {
        $data['komenda_do_wykonania'] = -1;
    }

    // D. Przycisk "Sprawdź wagę w misce"
    if (isset($input['sprawdz_miske']) && $input['sprawdz_miske'] === true) {
        $data['komenda_do_wykonania'] = -2;
    }

    // E. NOWOŚĆ: Przycisk "Taruj wagę"
    if (isset($input['taruj_wage']) && $input['taruj_wage'] === true) {
        $data['komenda_do_wykonania'] = -3;
    }

    // F. Zapis pomiaru przysłanego z ESP32
    if (isset($input['zapisz_wage_miski'])) {
        $data['waga_w_misce'] = floatval($input['zapisz_wage_miski']);
        $data['komenda_do_wykonania'] = 0; // Kasujemy komendę
    }

    // G. Zapis nowego harmonogramu
    if (isset($input['nowy_harmonogram'])) {
        $staryHarmonogram = $data['harmonogram'] ?? [];
        $nowyHarmonogram = $input['nowy_harmonogram'];

        foreach ($nowyHarmonogram as &$nowaPozycja) {
            $nowaPozycja['wydano'] = false;
            foreach ($staryHarmonogram as $staraPozycja) {
                if ($nowaPozycja['godzina'] === $staraPozycja['godzina']) {
                    $nowaPozycja['wydano'] = $staraPozycja['wydano'] ?? false;
                    break;
                }
            }
        }
        unset($nowaPozycja);

        $data['harmonogram'] = $nowyHarmonogram;
    }

    // H. Potwierdzenie wykonania zwykłej komendy
    if (isset($input['wykonano']) && $input['wykonano'] === true) {
        $data['komenda_do_wykonania'] = 0;
    }

    file_put_contents($file, json_encode($data, JSON_PRETTY_PRINT));
    
    echo json_encode(["status" => "success", "data" => $data]);
    exit;
}

// --- 5. OBSŁUGA ZAPYTAŃ GET ---
echo json_encode([
    "status" => "success",
    "serwer_czas" => date('H:i:s'),
    "komenda" => $data['komenda_do_wykonania'] ?? 0,
    "pojemnik_gramy" => $data['pojemnik_gramy'] ?? 0,
    "waga_w_misce" => $data['waga_w_misce'] ?? 0,
    "harmonogram" => $data['harmonogram'] ?? []
]);
?>
