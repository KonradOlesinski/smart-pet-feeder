<!DOCTYPE html>
<html lang="pl">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Automatyczny Podajnik Karmy</title>
    <style>
        body { font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif; background: #f4f7f6; margin: 0; padding: 20px; color: #333; }
        .container { max-width: 600px; margin: 0 auto; }
        .card { background: white; padding: 20px; border-radius: 12px; box-shadow: 0 4px 6px rgba(0,0,0,0.1); margin-bottom: 20px; }
        h2, h3 { margin-top: 0; color: #2c3e50; }
        .weight-display { font-size: 2.5em; font-weight: bold; color: #27ae60; text-align: center; margin: 10px 0; }
        .btn { background: #3498db; color: white; border: none; padding: 12px 20px; font-size: 1em; border-radius: 6px; cursor: pointer; width: 100%; margin-top: 10px; transition: 0.2s; }
        .btn:hover { background: #2980b9; }
        .btn-green { background: #2ecc71; }
        .btn-green:hover { background: #27ae60; }
        .btn-orange { background: #e67e22; }
        .btn-orange:hover { background: #d35400; }
        .btn-gray { background: #7f8c8d; }
        .btn-gray:hover { background: #95a5a6; }
        input[type="number"], input[type="time"] { width: 100%; padding: 10px; box-sizing: border-box; border: 1px solid #ccc; border-radius: 6px; margin-top: 5px; }
        .schedule-item { display: flex; gap: 10px; margin-bottom: 10px; align-items: center; }
        .schedule-item input { margin-top: 0; }
        .btn-danger { background: #e74c3c; width: auto; padding: 10px 15px; margin-top: 0; }
    </style>
</head>
<body>
    <div class="container">
        <h2>🐾 Podajnik Karmy</h2>

        <!-- STAN POJEMNIKA -->
        <div class="card">
            <h3>Karma w zbiorniku:</h3>
            <div class="weight-display" id="wagaDisplay">--- g</div>
            <label>Uzupełnij pojemnik (gramy):</label>
            <input type="number" id="nowaWagaPojemnika" value="500">
            <button class="btn" onclick="ustawPojemnik()">Zapisz zapas karmy</button>
        </div>

        <!-- WAGA W MISCE -->
        <div class="card">
            <h3>Aktualna waga w misce:</h3>
            <div class="weight-display" id="wagaMiskile" style="color: #2980b9;">--- g</div>
            <button class="btn btn-orange" onclick="zmierzwageMiski()">Sprawdź wagę w misce ⚖️</button>
            <button class="btn btn-gray" onclick="tarujWage()">Zeruj wagę (Tara) 🔄</button>
        </div>

        <!-- RĘCZNE WYDANIE & DŹWIĘK -->
        <div class="card">
            <h3>Sterowanie ręczne:</h3>
            <label>Porcja do wydania (g):</label>
            <input type="number" id="porcjaReczna" value="30">
            <button class="btn btn-green" onclick="wydajTeraz()">Wydaj karmę teraz 🍖</button>
            <button class="btn" style="background: #9b59b6; margin-top: 10px;" onclick="zagrajDzwiek()">Zadzwoń na pupila 🔔</button>
        </div>

        <!-- HARMONOGRAM -->
        <div class="card">
            <h3>Harmonogram karmienia:</h3>
            <div id="harmonogramList"></div>
            <button class="btn btn-gray" onclick="dodajWierszHarmonogramu()">+ Dodaj godzinę</button>
            <button class="btn btn-green" onclick="zapiszHarmonogram()">Zapisz harmonogram</button>
        </div>
    </div>

    <script>
        let harmonogramData = [];

        async function pobierzDane() {
            try {
                const res = await fetch('api.php');
                const data = await res.json();
                
                // Stan pojemnika
                if (document.getElementById('wagaDisplay')) {
                    document.getElementById('wagaDisplay').innerText = data.pojemnik_gramy + ' g';
                }
                
                // Wyświetlanie wagi w misce
                const elMiska = document.getElementById('wagaMiskile');
                if (elMiska) {
                    const komenda = parseInt(data.komenda);
                    if (komenda === -2) {
                        elMiska.innerText = 'Mierzenie... ⏳';
                    } else if (komenda === -3) {
                        elMiska.innerText = 'Zerowanie... 🔄';
                    } else {
                        elMiska.innerText = (data.waga_w_misce !== undefined ? data.waga_w_misce : 0) + ' g';
                    }
                }

                // Inicjalizacja harmonogramu
                if (harmonogramData.length === 0 && data.harmonogram) {
                    harmonogramData = data.harmonogram;
                    renderHarmonogram();
                }
            } catch (e) {
                console.error("Błąd pobierania danych:", e);
            }
        }

        async function wyslij(payload) {
            await fetch('api.php', {
                method: 'POST',
                headers: { 'Content-Type': 'application/json' },
                body: JSON.stringify(payload)
            });
            pobierzDane();
        }

        function ustawPojemnik() {
            const val = document.getElementById('nowaWagaPojemnika').value;
            wyslij({ ustaw_pojemnik: parseFloat(val) });
        }

        function wydajTeraz() {
            const val = document.getElementById('porcjaReczna').value;
            wyslij({ wydaj_teraz: parseFloat(val) });
        }

        function zagrajDzwiek() {
            wyslij({ zagraj_dzwiek: true });
        }

        function zmierzwageMiski() {
            document.getElementById('wagaMiskile').innerText = 'Mierzenie... ⏳';
            wyslij({ sprawdz_miske: true });
        }

        function tarujWage() {
            document.getElementById('wagaMiskile').innerText = 'Zerowanie... 🔄';
            wyslij({ taruj_wage: true });
        }

        function renderHarmonogram() {
            const list = document.getElementById('harmonogramList');
            list.innerHTML = '';
            harmonogramData.forEach((item, index) => {
                list.innerHTML += `
                    <div class="schedule-item">
                        <input type="time" value="${item.godzina}" onchange="harmonogramData[${index}].godzina = this.value">
                        <input type="number" value="${item.porcja}" placeholder="Gramy" onchange="harmonogramData[${index}].porcja = parseFloat(this.value)">
                        <button class="btn btn-danger" onclick="usunZHarmonogramu(${index})">X</button>
                    </div>
                `;
            });
        }

        function dodajWierszHarmonogramu() {
            harmonogramData.push({ godzina: "12:00", porcja: 30, wydano: false });
            renderHarmonogram();
        }

        function usunZHarmonogramu(index) {
            harmonogramData.splice(index, 1);
            renderHarmonogram();
        }

        function zapiszHarmonogram() {
            wyslij({ nowy_harmonogram: harmonogramData });
        }

        pobierzDane();
        setInterval(pobierzDane, 3000);
    </script>
</body>
</html>
