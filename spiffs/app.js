//==========================================================================
// Схема колонны и живые параметры
//
// Цвет = температура: синий (холодно) → зелёный → жёлтый → красный (горячо).
// По высоте аппарата градиент идёт от температуры КУБА (низ) к температуре
// КОЛОННЫ (верх). Если куб уже красный, а верх ещё холодный — труба
// переливается снизу вверх.

const bubbles = [];
const maxBubbles = 18;
const bubblesGroup = document.getElementById('bubbles-group');

// Область жидкости в кубе (совпадает с clipPath в SVG)
const CUBE_LIQUID = { x0: 86, x1: 214, yBottom: 536, yTop: 418 };

let currentHeaterPower = 0;

function createBubble() {
    if (!bubblesGroup || bubbles.length >= maxBubbles || currentHeaterPower < 8) return;

    const x = CUBE_LIQUID.x0 + Math.random() * (CUBE_LIQUID.x1 - CUBE_LIQUID.x0);
    const r = 1.6 + Math.random() * 3.2;
    const speed = 0.45 + Math.random() * 0.55 + (currentHeaterPower / 180);

    const circle = document.createElementNS('http://www.w3.org/2000/svg', 'circle');
    circle.setAttribute('cx', x);
    circle.setAttribute('cy', CUBE_LIQUID.yBottom);
    circle.setAttribute('r', r);
    circle.setAttribute('fill', 'rgba(255, 255, 255, 0.55)');
    bubblesGroup.appendChild(circle);

    bubbles.push({ el: circle, y: CUBE_LIQUID.yBottom, speed });
}

function animateBubbles() {
    for (let i = bubbles.length - 1; i >= 0; i--) {
        const b = bubbles[i];
        b.y -= b.speed;
        b.el.setAttribute('cy', b.y);
        if (b.y < CUBE_LIQUID.yTop) {
            bubblesGroup.removeChild(b.el);
            bubbles.splice(i, 1);
        }
    }
    if (Math.random() < (currentHeaterPower / 280)) createBubble();
    requestAnimationFrame(animateBubbles);
}
animateBubbles();

function lerp(a, b, t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    return a + (b - a) * t;
}

// Опорные точки шкалы: холодный синий → горячий красный
const TEMP_PALETTE = [
    { t: 15,  h: 218, s: 86, l: 56 },
    { t: 35,  h: 196, s: 78, l: 48 },
    { t: 55,  h: 92,  s: 68, l: 44 },
    { t: 75,  h: 42,  s: 94, l: 52 },
    { t: 95,  h: 12,  s: 90, l: 50 },
    { t: 115, h: 0,   s: 88, l: 40 }
];

function tempToColor(temp) {
    if (!isFinite(temp)) temp = 20;
    if (temp <= TEMP_PALETTE[0].t) {
        const p = TEMP_PALETTE[0];
        return `hsl(${p.h}, ${p.s}%, ${p.l}%)`;
    }
    const last = TEMP_PALETTE[TEMP_PALETTE.length - 1];
    if (temp >= last.t) {
        return `hsl(${last.h}, ${last.s}%, ${last.l}%)`;
    }
    for (let i = 0; i < TEMP_PALETTE.length - 1; i++) {
        const a = TEMP_PALETTE[i];
        const b = TEMP_PALETTE[i + 1];
        if (temp <= b.t) {
            const k = (temp - a.t) / (b.t - a.t);
            return `hsl(${lerp(a.h, b.h, k)}, ${lerp(a.s, b.s, k)}%, ${lerp(a.l, b.l, k)}%)`;
        }
    }
    return `hsl(${last.h}, ${last.s}%, ${last.l}%)`;
}

function setStopColor(id, color) {
    const el = document.getElementById(id);
    if (el) el.setAttribute('stop-color', color);
}

function setSwatch(id, color) {
    const el = document.getElementById(id);
    if (el) el.style.background = color;
}

function setAccent(id, color) {
    const el = document.getElementById(id);
    if (el) el.style.setProperty('--accent', color);
}

function powerToColor(percent) {
    const p = Math.max(0, Math.min(100, percent));
    if (p < 1) return '#94a3b8';
    return `hsl(${32 - p * 0.28}, ${70 + p * 0.2}%, ${48 - p * 0.08}%)`;
}

function fanToColor(percent) {
    const p = Math.max(0, Math.min(100, percent));
    if (p < 1) return '#94a3b8';
    return `hsl(${200 - p * 0.15}, ${60 + p * 0.25}%, ${52 - p * 0.1}%)`;
}

function updateVisuals(status) {
    currentHeaterPower = status.ten_power || 0;

    const tCube = status.temperature_kube;
    const tCol = status.temperature_column;
    const tRad = status.temperature_radiator;

    // Куб: дно чуть горячее поверхности
    setStopColor('cube-G0',   tempToColor(tCube + 6));
    setStopColor('cube-G50',  tempToColor(tCube));
    setStopColor('cube-G100', tempToColor(tCube - 10));

    // Колонна по высоте: низ = куб, верх = датчик колонны
    setStopColor('col-G0',   tempToColor(tCube));
    setStopColor('col-G20',  tempToColor(lerp(tCube, tCol, 0.20)));
    setStopColor('col-G40',  tempToColor(lerp(tCube, tCol, 0.40)));
    setStopColor('col-G60',  tempToColor(lerp(tCube, tCol, 0.60)));
    setStopColor('col-G80',  tempToColor(lerp(tCube, tCol, 0.80)));
    setStopColor('col-G100', tempToColor(tCol));

    // Рубашка холодильника — от температуры радиатора
    setStopColor('rad-G0',   tempToColor(tRad - 8));
    setStopColor('rad-G100', tempToColor(tRad + 4));

    const glow = document.getElementById('heat-glow');
    if (glow) {
        const power = Math.max(0, Math.min(100, currentHeaterPower));
        glow.setAttribute('opacity', (power / 100) * 0.55);
    }

    const drops = document.getElementById('product-drops');
    if (drops) {
        const boiling = currentHeaterPower > 8 && tCol > 35;
        drops.style.opacity = boiling ? '1' : '0.15';
    }

    const cubeColor = tempToColor(tCube);
    const colColor = tempToColor(tCol);
    const tenColor = powerToColor(currentHeaterPower);
    const fanColor = fanToColor(status.fan);
    const radColor = tempToColor(tRad);

    setAccent('param-cube', cubeColor);
    setAccent('param-column', colColor);
    setAccent('param-ten', tenColor);
    setAccent('param-fan', fanColor);
    setAccent('param-radiator', radColor);
    setSwatch('param-cube-swatch', cubeColor);
    setSwatch('param-column-swatch', colColor);
    setSwatch('param-ten-swatch', tenColor);
    setSwatch('param-fan-swatch', fanColor);
    setSwatch('param-radiator-swatch', radColor);

    const svgCube = document.getElementById('svg-temp-cube');
    const svgCol = document.getElementById('svg-temp-column');
    if (svgCube && isFinite(tCube)) svgCube.textContent = tCube.toFixed(1);
    if (svgCol && isFinite(tCol)) svgCol.textContent = tCol.toFixed(1);
}

//==========================================================================
// Функции для работы с управлением
//
// У устройства может быть несколько открытых страниц (телефоны/ПК).
// Источник истины — ESP32: раз в секунду читаем /api/distiller/status
// и рисуем ОДИНАКОВЫЙ режим/стадию на всех экранах.

let isUserSetManualPower = true;
let isPauseManualPower = false; 
let isUserSetMode = true;
let isPauseSetMode = false;
let isUserSetFan = true;
let isPauseSetFan = false;

// Соответствие radio value ↔ число режима в прошивке (dc_mode_e)
const MODE_BY_VALUE = {
    'manual': 0,
    'wash-distillation': 1,
    'spirit-rectification': 2,
    'autoclave': 3
};
const VALUE_BY_MODE = {
    0: 'manual',
    1: 'wash-distillation',
    2: 'spirit-rectification',
    3: 'autoclave'
};
const MODE_TITLE = {
    0: 'Ручной',
    1: 'Перегон браги',
    2: 'Дробная перегонка',
    3: 'Автоклав'
};

// Имена стадий по режиму. Индекс = status.stage с контроллера.
const STAGE_TITLE = {
    1: { 0: 'Ожидание', 1: 'Разогрев', 2: 'Дистилляция', 3: 'Завершение' },
    2: { 0: 'Ожидание', 1: 'Разогрев', 2: 'Отбор голов', 3: 'Отбор тела', 4: 'Отбор хвостов', 5: 'Завершение' },
    3: { 0: 'Ожидание', 1: 'Разогрев', 2: 'Выдержка', 3: 'Завершение' }
};

function formatDurationMs(ms) {
    if (!ms || ms < 0) ms = 0;
    const totalSeconds = Math.floor(ms / 1000);
    const hours = Math.floor(totalSeconds / 3600);
    const minutes = Math.floor((totalSeconds % 3600) / 60);
    const seconds = totalSeconds % 60;
    const hStr = hours.toString().padStart(2, '0');
    const mStr = minutes.toString().padStart(2, '0');
    const sStr = seconds.toString().padStart(2, '0');
    return `${hStr}:${mStr}:${sStr}`;
}

function stageTitle(mode, stage) {
    const table = STAGE_TITLE[mode];
    if (!table) return '—';
    return table[stage] || ('#' + stage);
}

// Показать панель выбранного режима (не отправляет команду на ESP)
function showModePanels(value) {
    const ids = ['manual-control', 'wash-control', 'spirit-control', 'autoclave-control'];
    ids.forEach(id => {
        const el = document.getElementById(id);
        if (el) el.style.display = 'none';
    });

    if (value === 'manual') {
        const el = document.getElementById('manual-control');
        if (el) el.style.display = 'block';
    } else if (value === 'wash-distillation') {
        const el = document.getElementById('wash-control');
        if (el) el.style.display = 'block';
    } else if (value === 'spirit-rectification') {
        const el = document.getElementById('spirit-control');
        if (el) el.style.display = 'block';
    } else if (value === 'autoclave') {
        const el = document.getElementById('autoclave-control');
        if (el) el.style.display = 'block';
    }
}

// Отправить номер режима на контроллер
async function sendMode(modeNumber) {
    try {
        const response = await fetch(`/api/distiller/mode?mode=${modeNumber}`);
        if (response.ok)
            console.log(`success set mode: ${modeNumber}`);
        else
            console.warn('set mode HTTP', response.status);
    } catch (err) {
        console.error('Ошибка смены режима:', err);
    }
}

function stopAutoMode() {
    // Стоп любого авторежима = ручной, нагрев выключит прошивка
    isPauseSetMode = true;
    sendMode(0);
}

//Переключатель режима управления
document.querySelectorAll('input[name="mode"]').forEach(el => 
{
    el.addEventListener('change', () =>
    {
        showModePanels(el.value);

        // Команду шлём только если radio нажал человек, а не опрос статуса
        if (isUserSetMode) {
            isPauseSetMode = true;
            sendMode(MODE_BY_VALUE[el.value] ?? 0);
        }
    });
});

// Обработчики активности ползунка
const slider = document.getElementById('manual-power');
// Обработчик: вызывается при движении ползунка
slider.addEventListener('change', (e) => 
{        
    // Вызываем только если изменение от пользователя
    if (isUserSetManualPower) 
    {
        setManualPower();
        isPauseManualPower = true;
    }
});
slider.addEventListener('input', (e) => 
{
    document.getElementById('manual-power-value').innerText = e.target.value + '%';        
    // Вызываем только если изменение от пользователя
    if (isUserSetManualPower)
        isPauseManualPower = true;
});

// Управление ТЭНом
async function setManualPower() 
{
    const power = document.getElementById('manual-power').value;
    try 
    {
        const response = await fetch(`/api/distiller/ten?power=${power}`);
        // Ничего не парсим — просто проверяем статус
        if (response.ok)
            console.log(`success /api/distiller/ten?power=${power}`);
        else
            console.warn(`Error /api/distiller/ten?power=${power}:`, response.status);
    } 
    catch (error) 
    {
        console.error('Ошибка сети:', error);
    }
}

//==========================================================================
// Вентилятор радиатора
// Авто — ступени по температуре из настроек.
// Ручной — ползунок, общий для всех клиентов (источник истины — ESP32).

async function sendFan(query) {
    try {
        const response = await fetch(`/api/distiller/fan?${query}`);
        if (response.ok)
            console.log('success /api/distiller/fan?' + query);
        else
            console.warn('fan HTTP', response.status);
    } catch (error) {
        console.error('Ошибка сети вентилятора:', error);
    }
}

function setFanManualWrapEnabled(manual) {
    const wrap = document.getElementById('fan-manual-wrap');
    if (!wrap) return;
    if (manual) wrap.classList.remove('disabled');
    else wrap.classList.add('disabled');
}

const fanSlider = document.getElementById('manual-fan');
if (fanSlider) {
    fanSlider.addEventListener('change', () => {
        if (!isUserSetFan) return;
        isPauseSetFan = true;
        sendFan('power=' + fanSlider.value);
    });
    fanSlider.addEventListener('input', (e) => {
        const label = document.getElementById('manual-fan-value');
        if (label) label.innerText = e.target.value + '%';
        if (isUserSetFan) isPauseSetFan = true;
    });
}

document.querySelectorAll('input[name="fan-mode"]').forEach(el => {
    el.addEventListener('change', () => {
        if (!isUserSetFan) return;
        isPauseSetFan = true;
        const manual = el.value === 'manual';
        setFanManualWrapEnabled(manual);
        if (manual) {
            const p = document.getElementById('manual-fan').value;
            sendFan('manual=1&power=' + p);
        } else {
            sendFan('manual=0');
        }
    });
});

function setFanControl(status) {
    setText('fan-live-speed', String(status.fan));
    setText('fan-live-mode', status.fan_manual ? 'ручной' : 'авто');

    if (isPauseSetFan) return;

    isUserSetFan = false;
    const want = status.fan_manual ? 'manual' : 'auto';
    const radio = document.querySelector(`input[name="fan-mode"][value="${want}"]`);
    if (radio) radio.checked = true;
    setFanManualWrapEnabled(!!status.fan_manual);

    if (fanSlider && status.fan_manual) {
        fanSlider.value = status.fan;
        const label = document.getElementById('manual-fan-value');
        if (label) label.innerText = status.fan + '%';
    }
    isUserSetFan = true;
}

async function toggleAutoclaveMode() {
    const btn = document.getElementById('autoclave-toggle-btn');
    let newMode = 0; // manual
    if (btn && btn.innerText === "Включить") {
        newMode = 3; // autoclave
    }
    isPauseSetMode = true;
    await sendMode(newMode);
}

function setText(id, text) {
    const el = document.getElementById(id);
    if (el) el.textContent = text;
}

// Обновить полосу режима — вызывается всегда, с любой открытой вкладки
function updateRunStatusBar(status) {
    const modeName = MODE_TITLE[status.mode] || ('#' + status.mode);
    const stName = (status.mode === 0) ? '—' : stageTitle(status.mode, status.stage);
    setText('run-status-mode', 'Режим: ' + modeName);
    setText('run-status-stage', 'Стадия: ' + stName);
    setText('run-status-temps',
        'Куб ' + status.temperature_kube.toFixed(1) + '°C / Колонна ' +
        status.temperature_column.toFixed(1) + '°C');
    setText('run-status-power', 'ТЭН ' + Math.round(status.ten_power) + '%');
    setText('run-status-fan', 'Вент ' + status.fan + '%' + (status.fan_manual ? ' руч.' : ' авто'));

    let extra = '';
    if (status.flags & 0x1) extra = 'плато клапана';
    if (status.flags & 0x2) extra = extra ? extra + ', скачок куба' : 'скачок куба';
    if (status.flags & 0x4) extra = extra ? extra + ', завершено' : 'завершено';
    if (status.mode === 3 && status.stage === 2 && status.stage_remain_ms > 0) {
        extra = (extra ? extra + ' · ' : '') + 'осталось ' + formatDurationMs(status.stage_remain_ms);
    }
    setText('run-status-extra', extra);
}

function updateModePanels(status) {
    const setpoint = (status.working_setpoint > 0) ? (status.working_setpoint.toFixed(1) + ' °C') : '—';
    const elapsed = formatDurationMs(status.stage_elapsed_ms);

    setText('wash-stage-name', stageTitle(1, status.mode === 1 ? status.stage : 0));
    setText('wash-stage-time', status.mode === 1 ? elapsed : '—');
    setText('wash-setpoint', status.mode === 1 ? setpoint : '—');

    setText('spirit-stage-name', stageTitle(2, status.mode === 2 ? status.stage : 0));
    setText('spirit-stage-time', status.mode === 2 ? elapsed : '—');
    setText('spirit-setpoint', status.mode === 2 ? setpoint : '—');
    const jumpWarn = document.getElementById('spirit-jump-warn');
    if (jumpWarn) jumpWarn.style.display = (status.mode === 2 && (status.flags & 0x2)) ? 'block' : 'none';

    setText('autoclave-stage-name', stageTitle(3, status.mode === 3 ? status.stage : 0));
    const holdEl = document.getElementById('autoclave-hold-time');
    if (holdEl) {
        if (status.mode === 3 && status.stage === 2)
            holdEl.textContent = 'осталось ' + formatDurationMs(status.stage_remain_ms) +
                ' (прошло ' + elapsed + ')';
        else if (status.mode === 3)
            holdEl.textContent = elapsed;
        else
            holdEl.textContent = '—';
    }
    const plateauNote = document.getElementById('autoclave-plateau-note');
    if (plateauNote) plateauNote.style.display = (status.mode === 3 && (status.flags & 0x1)) ? 'block' : 'none';
}

// Синхронизация органов управления с фактическим состоянием ESP32
function setControl(status) 
{    
    if(!isPauseManualPower)
    {
        document.getElementById('manual-power').value = Math.round(status.ten_power);
        document.getElementById('manual-power-value').innerText = Math.round(status.ten_power) + '%';
    }

    const autoclaveBtn = document.getElementById('autoclave-toggle-btn');
    if (autoclaveBtn) {
        if (status.mode === 3) {
            autoclaveBtn.innerText = "Выключить";
            autoclaveBtn.style.backgroundColor = "#e74c3c";
        } else {
            autoclaveBtn.innerText = "Включить";
            autoclaveBtn.style.backgroundColor = "";
        }
    }

    // Радиокнопки: не перебивать клик пользователя в этом же цикле
    if (!isPauseSetMode) {
        const want = VALUE_BY_MODE[status.mode] || 'manual';
        const radio = document.querySelector(`input[name="mode"][value="${want}"]`);
        if (radio && !radio.checked) {
            isUserSetMode = false;
            radio.checked = true;
            showModePanels(want);
            isUserSetMode = true;
        } else if (radio && radio.checked) {
            showModePanels(want);
        }
    }

    updateModePanels(status);
    setFanControl(status);

    isPauseManualPower = false;
    isPauseSetMode = false;
    isPauseSetFan = false;
}

//==========================================================================
// Получение текущего статуса перегонного аппарата
async function getDistillerStatus() {
    try {
        console.log("Отправка запроса: /api/distiller/status");        
        const response = await fetch('/api/distiller/status');
        if (!response.ok) throw new Error(`HTTP ${response.status}`);
        
        const buffer = await response.arrayBuffer();
        // Старый пакет 28 байт, новый — 48 (стадия, таймеры, уставка, флаги)
        if (buffer.byteLength < 28) 
            {
            throw new Error(`Недостаточно данных: получено ${buffer.byteLength}, ожидается 28`);
        }
        console.log("Статус ответа:", response.status, response.statusText, "ok =", response.ok, "данные:", buffer);
        const view = new DataView(buffer);
        const extra = buffer.byteLength >= 48;
        const hasFanMode = buffer.byteLength >= 52;
        return {
            mode:                 view.getUint32(0,  true),   // offset 0 — целое число
            temperature_column:   view.getFloat32(4,  true),  // offset 4
            temperature_kube:     view.getFloat32(8,  true),  // offset 8
            temperature_radiator: view.getFloat32(12, true),  // offset 12
            ten_power:            view.getFloat32(16, true),  // offset 16
            voltage_220V:         view.getFloat32(20, true),  // offset 20
            fan:                  view.getUint32(24, true),   // offset 24
            stage:                extra ? view.getUint32(28, true) : 0,
            stage_elapsed_ms:     extra ? view.getUint32(32, true) : 0,
            stage_remain_ms:      extra ? view.getUint32(36, true) : 0,
            working_setpoint:     extra ? view.getFloat32(40, true) : 0,
            flags:                extra ? view.getUint32(44, true) : 0,
            fan_manual:           hasFanMode ? view.getUint32(48, true) : 0
        };
    } catch (error) {
        console.error('Ошибка получения статуса:', error);
        return null;
    }
}

// При загрузке страницы
document.addEventListener('DOMContentLoaded', function() 
{
    updateDistillerStatus();    
    setInterval(updateDistillerStatus, 1000);
});

// Обновить отображение статуса перегонного аппарата
async function updateDistillerStatus() 
{   
    const status = await getDistillerStatus();
    if (!status) return; // ошибка запроса

    // Полоса режима обновляется на ЛЮБОМ экране — иначе второй клиент
    // на «Настройках» не увидит, что первый запустил перегон.
    updateRunStatusBar(status);
    setControl(status);

    const panel = document.getElementById('status-section');
    const panelVisible = panel && getComputedStyle(panel).display !== 'none';
    if (!panelVisible) return;
    
    updateVisuals(status);

    document.getElementById('temp-cube').textContent = status.temperature_kube.toFixed(1);
    document.getElementById('temp-column').textContent = status.temperature_column.toFixed(1);
    document.getElementById('ten-power').textContent = Math.round(status.ten_power);
    document.getElementById('fan-speed-percent').textContent = status.fan;
    document.getElementById('radiator-temperature').textContent = status.temperature_radiator.toFixed(1);
}

//==========================================================================
// Статистика / график
//
// Все точки копятся в statisticData. На canvas рисуем только «окно»:
// viewStart + viewCount. Так можно масштабировать и листать влево/вправо
// без плагина zoom (его нет в SPIFFS, только chart.umd.min.js).

let statisticData = [];       // массив полученных элементов {time, heater, column, kube}
let lastReceivedIndex = 0;    // индекс последнего элемента на клиенте
let updatingStatistic = false; // флаг, что обновление идет

let viewStart = 0;            // индекс первой видимой точки
let viewCount = 300;          // сколько точек видно (масштаб по X)
let followLive = true;        // если true — окно приклеено к хвосту
const VIEW_MIN = 20;
const VIEW_MAX = 4000;

// Инициализация графика
const ctx = document.getElementById('chart').getContext('2d');
const chart = new Chart(ctx, {
    type: 'line',
    data: {
        labels: [],
        datasets: [
            {
                label: 'Температура куба',
                borderColor: 'red',
                fill: false,
                data: [],
                pointHoverRadius: 2,
                pointRadius: 0,
            },
            {
                label: 'Температура колонны',
                borderColor: 'blue',
                fill: false,
                data: [],
                pointHoverRadius: 2,
                pointRadius: 0,
            },
            {
                label: 'Мощность ТЭНа',
                borderColor: 'green',
                fill: false,
                data: [],
                pointHoverRadius: 2,
                pointRadius: 0,
            }
        ]
    },
    options: {
        responsive: true,
        animation: false,
        scales: {
            x: { title: { display: true, text: 'Время' } },
            y: { title: { display: true, text: 'Значение' }, min: 0 }
        }
    }
});

function clampView() {
    const total = statisticData.length;
    if (viewCount < VIEW_MIN) viewCount = VIEW_MIN;
    if (viewCount > VIEW_MAX) viewCount = VIEW_MAX;
    if (total === 0) {
        viewStart = 0;
        return;
    }
    if (viewCount > total) viewCount = total;
    const maxStart = Math.max(0, total - viewCount);
    if (followLive) viewStart = maxStart;
    if (viewStart < 0) viewStart = 0;
    if (viewStart > maxStart) viewStart = maxStart;
}

function refreshChartWindow() {
    clampView();
    const end = Math.min(statisticData.length, viewStart + viewCount);
    const slice = statisticData.slice(viewStart, end);

    chart.data.labels = slice.map(item => formatTimeFromMs(item.time));
    chart.data.datasets[0].data = slice.map(item => item.kube);
    chart.data.datasets[1].data = slice.map(item => item.column);
    chart.data.datasets[2].data = slice.map(item => item.heater);

    const label = document.getElementById('chart-window-label');
    if (label) {
        if (statisticData.length === 0)
            label.textContent = 'окно: нет данных';
        else
            label.textContent = `окно: ${viewStart + 1}–${end} из ${statisticData.length}` +
                (followLive ? ' (живой хвост)' : '');
    }

    const panel = document.getElementById('statistic-section');
    if (panel && getComputedStyle(panel).display !== 'none') {
        chart.update('none');
    }
}

function chartZoom(factor, centerRatio) {
    // factor < 1 — крупнее (меньше точек), > 1 — мельче
    if (typeof centerRatio !== 'number') centerRatio = 0.5;
    const oldCount = viewCount;
    const center = viewStart + oldCount * centerRatio;
    followLive = false;
    viewCount = Math.round(oldCount * factor);
    clampView();
    viewStart = Math.round(center - viewCount * centerRatio);
    refreshChartWindow();
}

function chartPan(deltaPoints) {
    followLive = false;
    viewStart += deltaPoints;
    refreshChartWindow();
}

function chartFollowNow() {
    followLive = true;
    refreshChartWindow();
}

function bindChartControls() {
    const zoomIn = document.getElementById('chart-zoom-in');
    const zoomOut = document.getElementById('chart-zoom-out');
    const panLeft = document.getElementById('chart-pan-left');
    const panRight = document.getElementById('chart-pan-right');
    const followBtn = document.getElementById('chart-follow');
    const canvas = document.getElementById('chart');

    if (zoomIn) zoomIn.addEventListener('click', () => chartZoom(0.7, 0.5));
    if (zoomOut) zoomOut.addEventListener('click', () => chartZoom(1.4, 0.5));
    if (panLeft) panLeft.addEventListener('click', () => chartPan(-Math.max(10, Math.floor(viewCount * 0.25))));
    if (panRight) panRight.addEventListener('click', () => chartPan(Math.max(10, Math.floor(viewCount * 0.25))));
    if (followBtn) followBtn.addEventListener('click', chartFollowNow);

    if (!canvas) return;

    // Колёсико: масштаб вокруг курсора. preventDefault — страница не скроллится.
    canvas.addEventListener('wheel', (e) => {
        e.preventDefault();
        const rect = canvas.getBoundingClientRect();
        const ratio = rect.width > 0 ? ((e.clientX - rect.left) / rect.width) : 0.5;
        chartZoom(e.deltaY > 0 ? 1.2 : 0.8, ratio);
    }, { passive: false });

    // Перетаскивание мышью/пальцем: сдвиг окна по X
    let drag = null;
    canvas.addEventListener('pointerdown', (e) => {
        drag = { x: e.clientX, start: viewStart };
        followLive = false;
        canvas.setPointerCapture(e.pointerId);
        canvas.style.cursor = 'grabbing';
    });
    canvas.addEventListener('pointermove', (e) => {
        if (!drag) return;
        const rect = canvas.getBoundingClientRect();
        const pxPerPoint = (viewCount > 0 && rect.width > 0) ? (rect.width / viewCount) : 1;
        const dx = e.clientX - drag.x;
        viewStart = drag.start - Math.round(dx / pxPerPoint);
        refreshChartWindow();
    });
    const endDrag = (e) => {
        if (!drag) return;
        drag = null;
        canvas.style.cursor = 'grab';
        try { canvas.releasePointerCapture(e.pointerId); } catch (_) {}
    };
    canvas.addEventListener('pointerup', endDrag);
    canvas.addEventListener('pointercancel', endDrag);
}

document.addEventListener('DOMContentLoaded', bindChartControls);

function formatTimeFromMs(ms) {
    const totalSeconds = Math.floor(ms / 1000);
    const hours = Math.floor(totalSeconds / 3600);
    const minutes = Math.floor((totalSeconds % 3600) / 60);
    const seconds = totalSeconds % 60;

    // Добавляем ведущие нули
    const hStr = hours.toString().padStart(2, '0');
    const mStr = minutes.toString().padStart(2, '0');
    const sStr = seconds.toString().padStart(2, '0');

    return `${hStr}:${mStr}:${sStr}`;
}

function appendStatisticToChart(item) 
{
    statisticData.push(item);
}

async function lockStatisticBuffer() 
{
    try 
    {
        console.log("Отправка запроса: /api/statistic/lock");
        const resp = await fetch('/api/statistic/lock');
        console.log("Статус ответа:", resp.status, resp.statusText, "ok =", resp.ok);
        return resp.ok;
    }
    catch (e) 
    {
        console.error("Ошибка при запросе /api/statistic/lock:", e);
        return false;
    }
}

async function unlockStatisticBuffer() 
{
    try 
    {
        console.log("Отправка запроса: /api/statistic/unlock");

        const resp = await fetch('/api/statistic/unlock');

        console.log(
            "Статус ответа:",
            resp.status,
            resp.statusText,
            "ok =",
            resp.ok
        );

        return resp.ok;
    }
    catch (e) 
    {
        console.error("Ошибка при запросе /api/statistic/unlock:", e);
        return false;
    }
}

/**
 * Получить статус статистического буфера
 * @returns {Promise<{first_index: number, latest_index: number, size_available_data: number} | false>}
 */
async function getStatisticBufferStatus() 
{
    try 
    {
        console.log("Запрос статуса буфера: /api/statistic/status");
        const resp = await fetch('/api/statistic/status');

        if (!resp.ok) return false;

        const json = await resp.json();

        // читаем нужные поля
        const first_index = Number(json.firtst_index ?? json.first_index);
        const latest_index = Number(json.latest_index);
        const size_available_data = Number(json.size_available_data);

        if (isNaN(first_index) || isNaN(latest_index) || isNaN(size_available_data)) 
        {
            console.warn("Некорректные данные в ответе:", json);
            return false;
        }

        console.log("/api/statistic/status: ", json);
        return { first_index, latest_index, size_available_data };
    } 
    catch (e) 
    {
        console.error("Ошибка при запросе /api/statistic/status:", e);
        return false;
    }
}

/**
 * Получить статистику с ESP32 в бинарном формате
 * @param {number} first_index - первый индекс (включительно)
 * @param {number} latest_index - последний индекс (не включительно)
 * @returns {Promise<Array<Object>|false>} массив объектов { time, heater, column, kube } или false при ошибке
 */
async function getStatisticData(first_index, latest_index) 
{
    try 
    {
        const url = `/api/statistic/?first_index=${first_index}&latest_index=${latest_index}`;
        console.log("Запрос бинарной статистики:", url);

        const resp = await fetch(url);
        console.log("Статус ответа:", resp.status);

        if (!resp.ok) 
        {
            console.error("HTTP ошибка:", resp.status, resp.statusText);
            return false;
        }

        const arrayBuffer = await resp.arrayBuffer();
        const byteLength = arrayBuffer.byteLength; // ← КЛЮЧЕВАЯ СТРОКА

        if (byteLength % 13 !== 0) 
        {
            console.error("Некорректная длина данных: не кратна 13 байтам", byteLength);
            return false;
        }

        const dataView = new DataView(arrayBuffer);
        const count = byteLength / 13;
        const result = [];

        for (let i = 0; i < count; i++) 
        {
            const offset = i * 13;

            const time = dataView.getUint32(offset + 0, true);
            const heater = dataView.getUint8(offset + 4);
            const column = dataView.getFloat32(offset + 5, true);
            const kube = dataView.getFloat32(offset + 9, true);

            // И сохраняйте в результат
            result.push({ time, heater, column, kube });
        }

        console.log(`Получено ${result.length} точек`);
        return result;
    } 
    catch (e) 
    {
        console.error("Ошибка при запросе бинарной статистики:", e);
        return false;
    }
}

async function updateStatisticSection() 
{
    if (updatingStatistic) return; // предыдущий вызов не завершён
    updatingStatistic = true;

    const panel = document.getElementById('statistic-section');
    if (!panel || panel.offsetParent === null) 
    {
        updatingStatistic = false;
        return;
    }

    // Блокируем
    const locked = await lockStatisticBuffer();
    if (!locked) {
        updatingStatistic = false;
        return;
    }

    // Получаем текущий статус буфера
    const status = await getStatisticBufferStatus();
    if (!status) 
    {
        await unlockStatisticBuffer();
        updatingStatistic = false;
        return;
    }
    const { first_index, latest_index } = status;

    if(lastReceivedIndex < first_index)
        lastReceivedIndex = first_index;

    if (lastReceivedIndex < latest_index)
    {
        // Получаем все доступные данные
        const allData = await getStatisticData(lastReceivedIndex, latest_index);
        lastReceivedIndex = latest_index;

        if (allData && allData.length > 0) 
        {
            lastReceivedIndex = latest_index;
            allData.forEach(item => appendStatisticToChart(item));
            refreshChartWindow();
        }
    }
    else 
    {
        await unlockStatisticBuffer();
    }

    updatingStatistic = false;
    
}

document.addEventListener('DOMContentLoaded', function() 
{
    updateStatisticSection();    
    setInterval(updateStatisticSection, 1500);
});

//==========================================================================
// Функция для переключения между секциями
function switchSections(current = "control") {
    console.log('switchSections:', current);

    const statusSection = document.getElementById('status-section');
    const controlSection = document.getElementById('control-section');
    const statisticSection = document.getElementById('statistic-section');
    const tempSensorSection = document.getElementById('temp-sensor-settings');
    const folowDirectionSection = document.getElementById('flow-direction-settings');

    statusSection.style.display = 'none';
    controlSection.style.display = 'none';
    statisticSection.style.display = 'none';
    tempSensorSection.style.display = 'none';
    folowDirectionSection.style.display = 'none';
    const pidAutoclaveSection = document.getElementById('pid-autoclave');
    if (pidAutoclaveSection) pidAutoclaveSection.style.display = 'none';
    const modeParamsSection = document.getElementById('mode-params-settings');
    if (modeParamsSection) modeParamsSection.style.display = 'none';
    const fanSettingsSection = document.getElementById('fan-settings');
    if (fanSettingsSection) fanSettingsSection.style.display = 'none';
    
    if (current == "control") {
        statusSection.style.display = 'block';
        controlSection.style.display = 'block';
    } else if (current == "statistic") {
        statisticSection.style.display = 'block';
        refreshChartWindow();
    } else if (current == "tempsensor") {
        tempSensorSection.style.display = 'block';
    } else if (current == "flowdirection") {
        folowDirectionSection.style.display = 'block';
    } else if (current == 'pid-autoclave') {
        if (pidAutoclaveSection) pidAutoclaveSection.style.display = 'block';
    } else if (current == 'mode-params') {
        if (modeParamsSection) modeParamsSection.style.display = 'block';
        loadAllModeParams();
    } else if (current == 'fan') {
        if (fanSettingsSection) fanSettingsSection.style.display = 'block';
        loadFanParams();
    }
}

//==========================================================================
// Всплывающее меню в header
document.addEventListener("click", function (e) {    
    // Ищем ближайшую кнопку
    const clickedButton = e.target.closest('button');
    
    if (clickedButton) {
        // Ищем ближайший .btn-wrap, содержащий эту кнопку
        const wrap = clickedButton.closest('.btn-wrap');
        
        if (wrap) {
            // Проверяем, есть ли у этого wrap подменю
            const submenu = wrap.querySelector('.submenu');
            
            if (submenu) {
                // Закрываем другие открытые меню
                document.querySelectorAll(".btn-wrap.show").forEach(el => {
                    if (el !== wrap) el.classList.remove("show");
                });
                
                // Переключаем текущее меню
                wrap.classList.toggle("show");
                e.stopPropagation();
                return;
            }
        }
    }

    // Клик внутри подменю — не закрываем
    if (e.target.closest(".submenu")) {
        return;
    }

    // Клик вне — закрываем все меню
    document.querySelectorAll(".btn-wrap.show")
        .forEach(el => el.classList.remove("show"));
});
//==========================================================================
// Звуковой сигнал
function beep(frequency = 440, duration = 200) {
    const ctx = new (window.AudioContext || window.webkitAudioContext)();
    const oscillator = ctx.createOscillator();
    oscillator.type = 'square'; // тип сигнала: sine, square, sawtooth, triangle
    oscillator.frequency.setValueAtTime(frequency, ctx.currentTime);
    oscillator.connect(ctx.destination);
    oscillator.start();
    oscillator.stop(ctx.currentTime + duration / 1000);
}

//==========================================================================
// Функции для работы с модалками Wi-Fi AP
// Показываем модалку
function showAPmodal() {
    document.getElementById('wifi-AP-modal').style.display = 'block';
}

// Скрываем модалку
function hideAPmodal() {
    document.getElementById('wifi-AP-modal').style.display = 'none';
}

// Применение настройки AP
function setupAP() {
    const ssid = document.getElementById('ap-ssid').value;
    const pass = document.getElementById('ap-pass').value;

    if (pass.length < 8) {
        alert("Ошибка: пароль должен быть не менее 8 символов");
        return; // Прерываем выполнение функции
    }

    fetch(`/api/wifi/ap?ssid=${encodeURIComponent(ssid)}&pass=${encodeURIComponent(pass)}`)
        .then(res => res.json())
        .then(alert);

    hideAPmodal();
}

//==========================================================================
// Функции для работы с модалками Wi-Fi STA
// Показываем модалку
function showSTAmodal() {
    document.getElementById('wifi-STA-modal').style.display = 'block';
}

// Скрываем модалку
function hideSTAmodal() {
    document.getElementById('wifi-STA-modal').style.display = 'none';
}

// Пример подключения
function connectSTA() {
    const ssid = document.getElementById('sta-ssid').value;
    const pass = document.getElementById('sta-pass').value;
    fetch(`/api/wifi/sta?ssid=${ssid}&pass=${pass}`)
        .then(res => res.json())
        .then(alert);
    hideSTAmodal();
}

// Сканирование сетей через ESP32
async function scanWifi() {
    // 1. Стартуем сканирование
    console.log("Starting WiFi scan...");
    await fetch("/api/wifi/sta/scan/start");

    // 2. Ждём завершения
    console.log("Waiting for scan to complete...");

    for (;;) 
    {
        await new Promise(r => setTimeout(r, 300)); // 300ms пауза между запросами

        let resp = await fetch("/api/wifi/sta/scan/isdone");
        let data = await resp.json();

        if (data.wifi_sta_isdone === true) 
        {
            console.log("Scan completed");
            break;
        }
    }

    // 3. Получаем список сетей
    console.log("Fetching scan results...");
    let res = await fetch("/api/wifi/sta/scan/result");
    let aps = await res.json();

    console.log("Scan result:", aps);

    return aps;
}

//Запуск сканирования
async function scanNetworks() {
    let aps = await scanWifi(); // получаем список сетей

    const list = document.getElementById("wifi-list");
    list.innerHTML = ""; // очищаем список

    aps.forEach(ap => {
        // создаём элемент списка
        const item = document.createElement("li");

        // контейнер для текста SSID
        const ssidSpan = document.createElement("span");
        ssidSpan.className = "ssid";
        ssidSpan.textContent = ap.ssid;

        // графический индикатор уровня сигнала
        const rssiBar = document.createElement("div");
        rssiBar.className = "rssi-bar";

        // нормализация RSSI -100..0 -> 0..100%
        let signalStrength = Math.min(Math.max(ap.rssi + 100, 0), 100);
        rssiBar.style.background = `linear-gradient(to right, green ${signalStrength}%, #ccc ${signalStrength}%)`;

        // добавляем элементы в li
        item.appendChild(ssidSpan);
        item.appendChild(rssiBar);

        // обработчик клика: заполняем поле ввода SSID
        item.addEventListener("click", () => {
            document.getElementById("sta-ssid").value = ap.ssid;
        });

        // добавляем элемент в список
        list.appendChild(item);
    });
}

//==========================================================================
// Настройки датчиков температуры
function TempSensorSettings(type) {    
    if(type == "cube") {
        fetch(`/api/tempsensor/rom/cube`)
            .then(res => res.json())
    }
    else if(type == "column") {
        fetch(`/api/tempsensor/rom/column`)
            .then(res => res.json())
    }
}

// При загрузке страницы
document.addEventListener('DOMContentLoaded', function() 
{
    updateTempSensorROM();    
    setInterval(updateTempSensorROM, 1000);
});

async function getTempROM() {
    try 
    {
        const response = await fetch('/api/tempsensor/rom');
        if (!response.ok) throw new Error(`Ошибка: ${response.status}`);
        const data = await response.json();
        return data;
    } 
    catch (error) 
    {
        console.error('Ошибка получения ROM:', error);
        return null;
    }
}

// Обновить ROM датчика температуры
async function updateTempSensorROM() {
    const panel = document.getElementById('temp-sensor-settings');
    if (!panel || panel.offsetParent === null) return; // элемент реально скрыт
    

    const rom = await getTempROM();
    console.log('Обновление ROM датчиков температуры:', rom);
    if (!rom) return; // ошибка запроса

    document.getElementById('temp-sensor-kube-rom').innerText = rom.kube;
    document.getElementById('temp-sensor-column-rom').innerText = rom.column;
}
//==========================================================================
// Настройка положения направления потока
async function setFollowDirectionSettings(direction, value) 
{    
    try
    {
        if(value < 0 || value > 359)
            value = 359;

        const url = `/api/flow/set_parameters/?posotion=${direction}&angle=${value}`;
        console.log("Установка параметров направления потока:", url);

        const resp = await fetch(url);
        console.log("Статус ответа:", resp.status);

        if (!resp.ok) 
        {
            console.error("HTTP ошибка:", resp.status, resp.statusText);
            return false;
        }        
    } 
    catch (e) 
    {
        console.error("Ошибка при настройке управления потоком:", e);
        return false;
    }

    return true;
}

async function getFollowDirectionSettings() 
{
    try
    {
        const url = `/api/flow/get_parameters`;
        console.log("Получение параметров направления потока:", url);

        const resp = await fetch(url);
        console.log("Статус ответа:", resp.status);

        if (!resp.ok) 
        {
            console.error("HTTP ошибка:", resp.status, resp.statusText);
            return false;
        }

        const arrayBuffer = await resp.arrayBuffer();
        const byteLength = arrayBuffer.byteLength;

        if(byteLength != 12)
        {
            console.error("Некорректная длина данных:", byteLength);
            return false;
        }

        const dataView = new DataView(arrayBuffer);
        const angle1 = dataView.getUint32(0, true);
        const angle2 = dataView.getUint32(4, true);
        const angle3 = dataView.getUint32(8, true);
        return { angle1, angle2, angle3 };
    } 
    catch (e) 
    {
        console.error("Ошибка при получении настроек управления потоком:", e);
        return false;
    }
}

isUserSetFlowDirection = true;
isPauseSetFlowDirection = false;
// Обработчики
document.getElementById('flow-direction-position1-angle').addEventListener('change', (e) => 
{        
    // Вызываем только если изменение от пользователя
    if (isUserSetFlowDirection) 
    {
        const position = document.getElementById('flow-direction-position1-angle').value;
        setFollowDirectionSettings(1, position);
        isPauseSetFlowDirection = true;
    }
});
document.getElementById('flow-direction-position2-angle').addEventListener('change', (e) => 
{        
    // Вызываем только если изменение от пользователя
    if (isUserSetFlowDirection) 
    {
        const position = document.getElementById('flow-direction-position2-angle').value;
        setFollowDirectionSettings(2, position);
        isPauseSetFlowDirection = true;
    }
});
document.getElementById('flow-direction-position3-angle').addEventListener('change', (e) => 
{        
    // Вызываем только если изменение от пользователя
    if (isUserSetFlowDirection) 
    {
        const position = document.getElementById('flow-direction-position3-angle').value;
        setFollowDirectionSettings(3, position);
        isPauseSetFlowDirection = true;
    }
});

// При загрузке страницы
document.addEventListener('DOMContentLoaded', function() 
{
    updateFolowDirection();    
    setInterval(updateFolowDirection, 1500);
});

// Обновить ROM датчика температуры
async function updateFolowDirection() 
{
    const panel = document.getElementById('flow-direction-settings');
    if (panel && getComputedStyle(panel).display !== 'none') return; // Элемент не отображается
        
    const angles = await getFollowDirectionSettings();
    console.log('Обновление углов направления потока:', angles);
    if (!angles) return; // ошибка запроса

    isUserSetFlowDirection = false;
    if(!isPauseSetFlowDirection)
    {
        document.getElementById('flow-direction-position1-angle').value = angles.angle1;
        document.getElementById('flow-direction-position2-angle').value = angles.angle2;
        document.getElementById('flow-direction-position3-angle').value = angles.angle3;
    }
    isPauseSetFlowDirection = false;
    isUserSetFlowDirection = true;
}
//==========================================================================
// Настройка PID параметров 
async function setPIDSettings(module, parameter, value)
{
    console.log(module, parameter, value);
    try
    {
        const url = `/api/PID/set/?module=${module}&parameter=${parameter}&value=${value}`;
        console.log("Установка PID параметров:", url);

        const response = await fetch(url);
        if (!response.ok) throw new Error(`HTTP ${response.status}`);

        console.log("PID параметры успешно установлены");
        return true;
    }
    catch (e)
    {
        console.error("Ошибка при настройке PID параметров:", e);
        return false;
    }
}

async function requestGetPIDParameters(module)
{
    try
    {
        const url = `/api/PID/get/?name_module=${module}`;
        console.log("Получение параметров ПИД регулятора модуля ", module, ": ", url);

        const resp = await fetch(url);
        if (!resp.ok) 
        {
            console.error("HTTP ошибка:", resp.status, resp.statusText);
            return false;
        }

        const arrayBuffer = await resp.arrayBuffer();
        const byteLength = arrayBuffer.byteLength;

        if(byteLength != 72)
        {
            console.error("Некорректная длина данных PID:", byteLength);
            return false;
        }

        const dataView = new DataView(arrayBuffer);

        const pid = {
            param: {
                Kp: dataView.getFloat32(0, true),
                Ki: dataView.getFloat32(4, true),
                Kd: dataView.getFloat32(8, true),
                out_min: dataView.getFloat32(12, true),
                out_max: dataView.getFloat32(16, true),
                dt: dataView.getFloat32(20, true),
                integr_min: dataView.getFloat32(24, true),
                integr_max: dataView.getFloat32(28, true),
                d_filter: dataView.getFloat32(32, true)
            },
            status: {
                p_term: dataView.getFloat32(36, true),
                i_term: dataView.getFloat32(40, true),
                d_term: dataView.getFloat32(44, true),
                integral: dataView.getFloat32(48, true),
                prev_error: dataView.getFloat32(52, true),
                prev_deriv: dataView.getFloat32(56, true),
                setpoint: dataView.getFloat32(60, true),
                measurement: dataView.getFloat32(64, true),
                output: dataView.getFloat32(68, true)
            }
        };
        return pid;
    } 
    catch (e) 
    {
        console.error("Ошибка при получении настроек PID:", e);
        return false;
    }
}

function GUI_SetPIDAutoclave(section_name, param, value) 
{
    const section = document.getElementById(section_name);
    if (!section) return;

    // Обновляем input если он не в фокусе (чтобы не перебивать ввод пользователя)
    const input = section.querySelector(`input[data-param="${param}"]`);
    if (input && document.activeElement !== input) 
    {
        input.value = value;
        return;
    }

    // Обновляем текстовые элементы
    switch (param) 
    {
        case "p_term":    section.querySelector(".pid-p").textContent = value.toFixed(2); break;
        case "i_term":    section.querySelector(".pid-i").textContent = value.toFixed(2); break;
        case "d_term":    section.querySelector(".pid-d").textContent = value.toFixed(2); break;
        case "setpoint":  section.querySelector(".pid-set").textContent = value.toFixed(1) + " °C"; break;
        case "measurement": section.querySelector(".pid-meas").textContent = value.toFixed(1) + " °C"; break;
        case "heater_output": section.querySelector(".pid-out").textContent = value.toFixed(1) + " %"; break;
    }
}

async function getPIDParameters(module) 
{
    const pidPanel = document.getElementById('pid-autoclave');
    const isPidVisible = pidPanel && getComputedStyle(pidPanel).display !== 'none';

    if (!isPidVisible) return;

    const pid = await requestGetPIDParameters("autoclave_mode");
    if (!pid) return;

    if (isPidVisible) {
        GUI_SetPIDAutoclave("pid-autoclave", "Kp", pid.param.Kp);
        GUI_SetPIDAutoclave("pid-autoclave", "Ki", pid.param.Ki);
        GUI_SetPIDAutoclave("pid-autoclave", "Kd", pid.param.Kd);
        GUI_SetPIDAutoclave("pid-autoclave", "out_min", pid.param.out_min);
        GUI_SetPIDAutoclave("pid-autoclave", "out_max", pid.param.out_max);
        GUI_SetPIDAutoclave("pid-autoclave", "dt", pid.param.dt);
        GUI_SetPIDAutoclave("pid-autoclave", "integr_min", pid.param.integr_min);
        GUI_SetPIDAutoclave("pid-autoclave", "integr_max", pid.param.integr_max);
        GUI_SetPIDAutoclave("pid-autoclave", "d_filter", pid.param.d_filter);

        GUI_SetPIDAutoclave("pid-autoclave", "p_term", pid.status.p_term);
        GUI_SetPIDAutoclave("pid-autoclave", "i_term", pid.status.i_term);
        GUI_SetPIDAutoclave("pid-autoclave", "d_term", pid.status.d_term);
        GUI_SetPIDAutoclave("pid-autoclave", "setpoint", pid.status.setpoint);
        GUI_SetPIDAutoclave("pid-autoclave", "measurement", pid.status.measurement);
        GUI_SetPIDAutoclave("pid-autoclave", "heater_output", pid.status.output);
    }
}

document.addEventListener('DOMContentLoaded', function() 
{
    setInterval(() => { getPIDParameters("autoclave_mode"); }, 1500);

    const targetTempInput = document.getElementById('autoclave-target-temp');
    if(targetTempInput) {
        targetTempInput.addEventListener('change', async (e) => {
            const temp = e.target.value;
            try {
                const response = await fetch(`/api/distiller/cube_temperature?temperature=${temp}`);
                if(response.ok) console.log(`success set target temp: ${temp}`);
            } catch(err) {
                console.error(err);
            }
        });
    }
});

//==========================================================================
// Параметры авторежимов
// Бинарный ответ: подряд float32 little-endian в том же порядке, что структуры C.

const MODE_PARAM_FIELDS = {
    spirit: [
        'P_heat_start', 'T_col_start', 'P_heads_base', 'P_heads_step',
        'Time_heads_interval', 'T_heads_stable', 'T_heads_band', 'Time_heads_stable',
        'T_body_end', 'T_body_jump_max', 'Time_body_jump_window',
        'P_tails', 'T_tails_min', 'T_tails_max'
    ],
    wash: [
        'P_heat_start', 'dT_vapor', 'dt_vapor', 'P_pot_distill', 'T_end_pot', 'T_end_source'
    ],
    autoclave: [
        'T_auto_target', 'Timer_hold', 'plateau_dT', 'plateau_dt', 'hysteresis', 'P_heat_max'
    ],
    fan: [
        'cooldown_s', 'T1', 'P1', 'T2', 'P2', 'T3', 'P3', 'T4', 'P4', 'T5', 'P5'
    ]
};

async function setModeParam(mode, parameter, value) {
    try {
        const url = `/api/mode/params/set?mode=${encodeURIComponent(mode)}&parameter=${encodeURIComponent(parameter)}&value=${encodeURIComponent(value)}`;
        const resp = await fetch(url);
        if (!resp.ok) {
            console.error('setModeParam HTTP', resp.status);
            return false;
        }
        console.log('setModeParam', mode, parameter, value);
        return true;
    } catch (e) {
        console.error('setModeParam', e);
        return false;
    }
}

async function getModeParams(mode) {
    try {
        const resp = await fetch(`/api/mode/params/get?mode=${encodeURIComponent(mode)}`);
        if (!resp.ok) return null;
        const buf = await resp.arrayBuffer();
        const fields = MODE_PARAM_FIELDS[mode];
        if (!fields) return null;
        const need = fields.length * 4;
        if (buf.byteLength < need) {
            console.error('getModeParams: мало байт', buf.byteLength, 'нужно', need);
            return null;
        }
        const view = new DataView(buf);
        const out = {};
        fields.forEach((name, i) => {
            out[name] = view.getFloat32(i * 4, true);
        });
        return out;
    } catch (e) {
        console.error('getModeParams', e);
        return null;
    }
}

function fillModeParamInputs(mode, values, rootSelector) {
    if (!values) return;
    const root = rootSelector ? document.querySelector(rootSelector) : document;
    if (!root) return;
    root.querySelectorAll(`input[data-mode="${mode}"]`).forEach(input => {
        // Не сбивать человека, который сейчас печатает в этом поле
        if (document.activeElement === input) return;
        const key = input.dataset.param;
        if (key in values) input.value = values[key];
    });
}

async function loadFanParams() {
    const panel = document.getElementById('fan-settings');
    if (!panel || getComputedStyle(panel).display === 'none') return;
    const fan = await getModeParams('fan');
    fillModeParamInputs('fan', fan, '#fan-settings');
}

async function loadAllModeParams() {
    const panel = document.getElementById('mode-params-settings');
    const settingsVisible = panel && getComputedStyle(panel).display !== 'none';

    if (settingsVisible) {
        const spirit = await getModeParams('spirit');
        fillModeParamInputs('spirit', spirit);
        const wash = await getModeParams('wash');
        fillModeParamInputs('wash', wash);
    }

    const autoclave = await getModeParams('autoclave');
    if (settingsVisible) fillModeParamInputs('autoclave', autoclave);

    // Поле цели на панели автоклава — то же T_auto_target, общее для всех клиентов
    const target = document.getElementById('autoclave-target-temp');
    if (target && autoclave && document.activeElement !== target) {
        target.value = autoclave.T_auto_target;
    }
}

document.addEventListener('DOMContentLoaded', function() {
    document.querySelectorAll('#mode-params-settings input[data-mode], #fan-settings input[data-mode]').forEach(input => {
        input.addEventListener('change', () => {
            setModeParam(input.dataset.mode, input.dataset.param, input.value);
        });
    });
    loadAllModeParams();
    setInterval(loadAllModeParams, 2500);
    setInterval(loadFanParams, 2500);
});

//==========================================================================
