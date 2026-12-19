/* NixieSync. The ESPHome server embeds this module and dashboard.css in flash. */
document.documentElement.lang = "en";
document.title = "NixieSync · NIX6";
const viewport = document.createElement("meta");
viewport.name = "viewport";
viewport.content = "width=device-width, initial-scale=1";

// Reuse ESPHome's empty icon link for the three tubes in the header.
const favicon = document.head.querySelector('link[rel~="icon"]') || document.createElement("link");
favicon.rel = "icon";
favicon.type = "image/svg+xml";
favicon.setAttribute("sizes", "any");
favicon.href = "data:image/svg+xml," + encodeURIComponent(`<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 32">
  <rect width="32" height="32" rx="7" fill="#111b25"/>
  <g transform="translate(2.25 0) skewX(-8)" stroke="#ffbb80" stroke-width="2.2" stroke-linejoin="round">
    <path fill="none" d="M4 23V12a2.5 2.5 0 0 1 5 0v11z M23 23V12a2.5 2.5 0 0 1 5 0v11z"/>
    <path fill="#794321" d="M13 27V7a3 3 0 0 1 6 0v20z"/>
  </g>
</svg>`);
document.head.append(viewport, favicon);

const $ = id => document.getElementById(id);

// These are the UTF-8 domain/name IDs emitted by ESPHome's event stream.
const entities = {
  time: "text_sensor/Clock display",
  zone: "text/Time zone",
  clockRequest: "text/Clock display request",
  lastSync: "text_sensor/Last Successful Sync",
  syncStatus: "text_sensor/Clock status",
  ntp: "text_sensor/NTP server",
  ntpStatus: "text_sensor/NTP status",
  ntpSample: "text_sensor/Last NTP sample",
  usb: "binary_sensor/Clock Connected",
  sync: "button/Sync Now",
  tubes: "light/Display",
  led: "light/RGB Backlight",
  auto: "button/Restore automatic lighting",
  coloursCommand: "text/LED colours command",
  coloursReply: "text_sensor/LED colours reply",
  weeklyCommand: "text/Weekly timer command",
  weeklyReply: "text_sensor/Weekly timer reply",
  nightCommand: "text/Night settings command",
  nightReply: "text_sensor/Night settings reply",
  antiCommand: "text/Anti-poisoning command",
  antiReply: "text_sensor/Anti-poisoning reply",
  digits: "text/Display number",
  hold: "number/Display seconds (0 holds, 2–254 timed)",
  show: "button/Show number",
  date: "button/Show date",
  temperatureScreen: "button/Show temperature",
  clear: "button/Clear display override",
  duration: "text/Timer duration (HH:MM:SS)",
  start: "button/Start timer",
  pause: "button/Pause timer",
  resume: "button/Resume timer",
  stop: "button/Stop timer",
  timerReply: "text_sensor/Timer at last reply",
  buzzer: "button/Test buzzer",
  readings: "text_sensor/Readings status",
  refresh: "button/Refresh readings",
  live: "button/Live readings for 60 seconds",
  view: "text/Measurement view",
  details: "text_sensor/Device details",
  sample: "text_sensor/Diagnostic sample",
  receipt: "text_sensor/Last clock action",
  hardware: "text_sensor/Hardware Revision",
  firmware: "text_sensor/Firmware Version",
  ip: "text_sensor/S3 IP address",
  version: "text_sensor/Bridge version",
  restart: "button/Restart S3"
};
const iconPaths = {
  clock: "M21 12A9 9 0 1 1 3 12A9 9 0 1 1 21 12ZM12 6V12H17",
  palette: "M12 2A10 10 0 1 0 12 22C15 22 15 19 14 18C13 16 14 15 16 15H18C24 15 24 2 12 2ZM7 11a.7 .7 0 1 1-1.4 0a.7 .7 0 1 1 1.4 0M11 7a.7 .7 0 1 1-1.4 0a.7 .7 0 1 1 1.4 0M17 8a.7 .7 0 1 1-1.4 0a.7 .7 0 1 1 1.4 0",
  spark: "M10 3L12.6 10L19 12.5L12.6 15L10 22L7.4 15L1 12.5L7.4 10ZM19 1V7M16 4H22",
  bolt: "M14 2L4 14L11 15L10 22L20 9L13 8Z",
  sync: "M20 9A8 8 0 0 0 6 6L3 9 M3 4V9H8 M4 15A8 8 0 0 0 18 18L21 15 M21 20V15H16",
  lamp: "M7 17V8A5 5 0 0 1 17 8V17ZM9 20H15 M10 16V11L14 8V16",
  digits: "M7 5H4V19H7 M17 5H20V19H17 M9 10L12 7V17 M9 17H15",
  timer: "M9 2H15 M12 2V5 M18 7L20 5 M20 14A8 8 0 1 1 4 14A8 8 0 1 1 20 14 M12 9V14L15 15",
  readings: "M2 13H6L9 5L13 19L16 10L18 13H22",
  speed: "M9 2H15 M12 2V5 M18 7L20 5 M20 13A8 8 0 1 1 4 13A8 8 0 1 1 20 13 M12 13L15 9",
  chip: "M6 6H18V18H6Z M9 2V5 M15 2V5 M9 19V22 M15 19V22 M2 9H5 M2 15H5 M19 9H22 M19 15H22 M10 10H14V14H10Z",
  thermometer: "M10 14V5A2 2 0 0 1 14 5V14A4 4 0 1 1 10 14 M12 10V17",
  sun: "M16 12A4 4 0 1 1 8 12A4 4 0 1 1 16 12 M12 2V4 M12 20V22 M2 12H4 M20 12H22 M5 5L6.5 6.5 M17.5 17.5L19 19 M5 19L6.5 17.5 M17.5 6.5L19 5",
  day: "M3 16H21 M5 19H19 M7 16A5 5 0 0 1 17 16 M12 4V7 M3 9L5 11 M21 9L19 11",
  mode: "M20 14A8.5 8.5 0 0 1 10 3A9 9 0 1 0 20 14Z"
};
const icon = name => `<canvas class="icon" data-icon="${name}" width="48" height="48" aria-hidden="true"></canvas>`;
function button(key, title, style = "", glyph = "") {
  return `<button type="button" class="button ${style}" data-cmd="${key}" disabled>${glyph ? icon(glyph) : ""}${title}</button>`;
}
function toggle(key, title) {
  return `<label class="switch-line"><span>${title}</span><input type="checkbox" role="switch" id="${key}" disabled><i aria-hidden="true"></i></label>`;
}
function range(id, label, max, glyph = "") {
  return `<div class="range-row"><label for="${id}">${label}</label><output id="${id}-out" for="${id}">—</output>
    ${glyph ? icon(glyph) : ""}<input id="${id}" type="range" min="1" max="${max}" value="1" disabled></div>`;
}
function panel(id, glyph, title, summaryId, contents, open = false) {
  return `<details class="panel" id="${id}" ${open ? "open" : ""}><summary>
    <span class="panel-icon">${icon(glyph)}</span><h3>${title}</h3><span class="preview" id="${summaryId}"></span><span class="chev" aria-hidden="true"></span>
    </summary><div class="panel-body">${contents}</div></details>`;
}
function fact(name, key) {
  return `<div class="fact"><dt>${name}</dt><dd data-value="${key}">—</dd></div>`;
}
function sensorTile(glyph, name, key) {
  return `<div class="tile">${icon(glyph)}<div><span class="tile-label">${name}</span><strong id="tile-${key}">—</strong></div></div>`;
}
function lampFace() {
  return Array.from({length:6}, (_, i) =>
    (i === 2 || i === 4 ? '<i class="colon" aria-hidden="true"></i>' : "") +
    `<div class="bulb"><canvas width="96" height="140" aria-hidden="true" data-tube="${i}"></canvas></div>`
  ).join("");
}

const lighting = `
  <div class="split controls-pair">
    <div class="subsection">
      ${toggle("tube-power","Tube display")}
      ${range("tube-step","Brightness level",8)}
      <div class="readback"><span>Estimated level</span><b data-value="tubeLevel">—</b></div>
    </div>
    <div class="subsection">
      ${toggle("led-power","RGB backlight")}
      ${range("led-level","Brightness",100)}
      <div class="readback"><span>Measured RGB</span><b data-value="actualRGB">—</b></div>
    </div>
  </div>
  <div class="colour-row">
    <label class="field">Backlight colour<span class="picker"><input id="colour" type="color" aria-label="Backlight colour" disabled><span id="colour-label">—</span></span></label>
  </div>
  <div class="panel-foot">${button("auto","Restore automatic lighting")}</div>`;

// One draft covers both panels because the clock saves these settings together.
function optionsRow(key, label, options) {
  return `<div class="anti-row">
    <label for="pref-${key}">${label}</label>
    <div class="anti-choice"><select id="pref-${key}" disabled>
      ${options.map((option,i) => `<option value="${i}">${option}</option>`).join("")}
    </select></div>
  </div>`;
}
function radioRow(key, label, options, values = ["0","1"]) {
  return `<div class="pref-choices" role="radiogroup" aria-label="${label}">
    ${options.map((option,i) => `<label><input type="radio" name="pref-${key}" value="${values[i]}" disabled>${option}</label>`).join("")}
  </div>`;
}
function checkOption(key, label) {
  return `<label><input type="checkbox" id="pref-${key}" disabled>${label}</label>`;
}
function settingsPanel(id, glyph, title, subtitle, body) {
  return `<details class="panel pref-panel" id="${id}">
    <summary>
      <span class="panel-icon">${icon(glyph)}</span><h3>${title}</h3><span class="chev" aria-hidden="true"></span>
      <span class="anti-description">${subtitle}</span>
    </summary>
    <div class="panel-body">
      <div class="pref-wait">Waiting for the clock</div>
      <div class="pref-fields" hidden>${body}</div>
    </div>
  </details>`;
}
const preferences = `
  <div id="clock-settings">
    ${settingsPanel("time-date","clock","Time &amp; Date","Choose how the clock shows the time and date.",`
      <div class="anti-row">${radioRow("hours","Hour format",["12 hour","24 hour"],["1","0"])}</div>
      <div class="anti-row">${radioRow("order","Date format",["DD/MM/YY","MM/DD/YY"])}</div>
      <div class="anti-row pref-choices">${checkOption("pad","Show leading zero on hour")}</div>`)}
    ${settingsPanel("display-effects","spark","Display &amp; Effects","Choose when to show the date and temperature, set the colons and adjust button sounds.",`
      ${optionsRow("interval","Display cycling mode",["Show time only","Every 30 seconds","Every minute","Every 5 minutes"])}
      <div class="anti-row pref-choices" id="pref-screens" hidden>
        ${checkOption("date","Show date")}${checkOption("temperature","Show temperature")}
      </div>
      <div class="anti-row">${radioRow("unit","Temperature unit",["Celsius","Fahrenheit"])}</div>
      ${optionsRow("colon","Colon animation",["Off","Flash fast","Flash slow","Static on"])}
      <div class="anti-row">
        <h4>Feedback</h4>
        ${toggle("pref-beep","Beep on button press")}
        <div id="pref-volume-row" hidden>${radioRow("volume","Button volume",["Quiet","Loud"])}</div>
      </div>`)}
    <div id="pref-actions" hidden>
      <span id="pref-status" role="status"></span>
      <div class="actions">
        <button type="button" class="button quiet" id="pref-discard">Discard</button>
        <button type="button" class="button primary" id="pref-apply">Apply Changes</button>
      </div>
    </div>
  </div>`;

function choiceMenu(id,label,options) {
  return `<label for="${id}">${label}</label>
    <div class="anti-choice"><select id="${id}" disabled>
      ${options.map((text,i) => `<option value="${i}">${text}</option>`).join("")}
    </select></div>`;
}
function timeChoice(id,label,placeholder = "Choose a time") {
  const slots = Array.from({length:96},(_,i) =>
    String(Math.floor(i/4)).padStart(2,"0") + ":" + String(i%4*15).padStart(2,"0"));
  return `<div>${choiceMenu(id,label,[...slots,placeholder])}</div>`;
}
const channels = ["Red","Green","Blue"];
const screens = ["Time","Date","Temperature"];
const palette = ["Red","Green","Blue","Yellow","Cyan","Magenta","White","Custom"];
const coloursPanel = `
  <details id="led-colours" class="panel pref-panel">
    <summary>
      <span class="panel-icon">${icon("palette")}</span><h3>LED Colours</h3><span class="chev" aria-hidden="true"></span>
      <span class="anti-description">Choose a colour and brightness for each screen. All screens set to Custom share one colour.</span>
    </summary>
    <div class="panel-body">
      <div id="colours-fields" hidden>
        <div class="anti-row">
          <h4>Custom RGB colour</h4>
          <div class="rgb-editor">
            <div class="rgb-sliders">${channels.map((name,i) => `
              <div class="rgb-channel">
                <label for="custom-${i}">${name[0]}</label>
                <input type="range" id="custom-${i}" aria-label="${name}" min="0" max="31" disabled>
                <output id="custom-${i}-out" for="custom-${i}"></output>
              </div>`).join("")}</div>
            <div class="rgb-preview"><div id="colour-swatch"></div>Preview<span id="colour-hex"></span></div>
          </div>
        </div>
        <div class="anti-row">
          <h4>Screen assignments</h4>
          ${screens.map((name,i) => `
            <div class="screen-profile">
              <div>${choiceMenu("screen-"+i,name+" screen",palette)}</div>
              <div class="range-row">
                <label for="screen-level-${i}">Brightness</label>
                <output id="screen-level-${i}-out" for="screen-level-${i}"></output>
                ${icon("sun")}<input type="range" id="screen-level-${i}" aria-label="${name} brightness" min="0" max="31" disabled>
              </div>
            </div>`).join("")}
        </div>
      </div>
      <div class="panel-foot" id="colours-footer">
        <span id="colours-status" role="status">Waiting for the clock</span>
        <button type="button" class="button quiet" id="colours-retry" hidden>Read again</button>
        <div class="actions" id="colours-actions" hidden>
          <button type="button" class="button quiet" id="colours-discard">Discard</button>
          <button type="button" class="button primary" id="colours-apply">Apply Changes</button>
        </div>
      </div>
    </div>
  </details>`;

const nightPanel = `
  <details id="night-mode" class="panel pref-panel">
    <summary>
      <span class="panel-icon">${icon("sun")}</span><h3>Brightness &amp; Night Mode</h3><span class="chev" aria-hidden="true"></span>
      <span class="anti-description">Set day and night brightness and choose when the clock switches between them.</span>
    </summary>
    <div class="panel-body">
      <div id="night-fields" hidden>
        <div class="anti-row">
          <h4>Display brightness</h4>
          ${range("night-day","Day-time level",8,"sun")}
          ${range("night-level","Night-time level",8,"mode")}
        </div>
        <div class="anti-row">
          <h4>Night-time LEDs</h4>
          ${choiceMenu("night-led","LED behaviour at night",["LEDs off","Low (15% preset)","50%","No change"])}
        </div>
        <div class="anti-row">
          <h4>Night-time detection</h4>
          ${choiceMenu("night-method","Detection method",["Based on ambient light sensor","Fixed schedule"])}
          <div id="night-ambient">
            <button type="button" id="night-measure" disabled>${icon("lamp")}Measure Current Light Level</button>
            ${range("night-threshold","Night threshold",255)}
          </div>
          <div id="night-schedule" hidden>
            ${timeChoice("night-start","Night starts at")}${timeChoice("night-end","Night ends at")}
            <small>Uses the clock’s local time in 15-minute steps.</small>
          </div>
        </div>
        <div class="anti-row">
          <h4>Dynamic brightness</h4>
          <small>Adjust brightness automatically as room light changes during the day.</small>
          <div class="pref-choices">
            ${checkOption("auto-display","Autoscale display brightness")}
            ${checkOption("auto-led","Autoscale LED brightness")}
          </div>
          <small id="night-hint" hidden>For autoscaling, set the day level above the night level.</small>
        </div>
      </div>
      <div class="panel-foot" id="night-footer">
        <span id="night-status" role="status">Waiting for the clock</span>
        <button class="button quiet" type="button" id="night-retry" hidden>Read again</button>
        <div class="actions" id="night-actions" hidden>
          <button type="button" class="button quiet" id="night-discard">Discard</button>
          <button type="button" class="button primary" id="night-apply">Apply Changes</button>
        </div>
      </div>
    </div>
  </details>`;

const weekdays = ["Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"];
const weeklyPanel = `
  <details id="on-off-timer" class="panel pref-panel">
    <summary>
      <span class="panel-icon">${icon("timer")}</span><h3>On/Off Timer</h3><span class="chev" aria-hidden="true"></span>
      <span class="anti-description">Choose when the display turns on and off, up to twice each day.</span>
    </summary>
    <div class="panel-body">
      <div id="weekly-fields" hidden>
        <div class="anti-row">${choiceMenu("weekly-power","Behaviour after power loss",["Always on","Restore previous state"])}</div>
        <div class="anti-row weekly-schedule">
          <div id="weekly-days" role="tablist" aria-label="Day of the week">
            ${weekdays.map((day,i) => `<button type="button" role="tab" id="weekly-day-${i}"
              aria-label="${day}" aria-controls="weekly-day" disabled>${day.slice(0,3)}</button>`).join("")}
          </div>
          <div id="weekly-day" role="tabpanel">
            ${["A","B"].map((name,i) => `
              <div class="weekly-timer" role="group" aria-label="Timer ${name}">
                ${toggle("weekly-enabled-"+i,"Timer "+name)}
                <div class="weekly-times" id="weekly-times-${i}" hidden>
                  ${timeChoice("weekly-on-"+i,"Turn on","Set time")}
                  ${timeChoice("weekly-off-"+i,"Turn off","Set time")}
                </div>
              </div>`).join("")}
          </div>
          <small>Times use the clock’s local time in 15-minute steps.</small>
        </div>
      </div>
      <div class="panel-foot" id="weekly-footer">
        <span id="weekly-status" role="status"></span>
        <button type="button" class="button quiet" id="weekly-retry" hidden>Read again</button>
        <div class="actions" id="weekly-actions" hidden>
          <button type="button" class="button quiet" id="weekly-discard">Discard</button>
          <button type="button" class="button primary" id="weekly-apply">Apply Changes</button>
        </div>
      </div>
    </div>
  </details>`;

const antiMenus = [
  ["interval", "Anti-poisoning interval", ["Runs every hour, on the hour","Runs on a random minute every hour",
    "Runs every 10 minutes","Runs on a random minute every 10 minutes"]],
  ["pattern", "Anti-poison pattern", ["Slot machine 1","Slot machine 2","All fade","Random digits"]],
  ["during", "LED colour during anti-poisoning", ["LED colour does not change","LED colour cycles through colours"]],
  ["after", "LED colour after anti-poisoning", ["LED colour does not change","LED colour changes to next preset","LED colour changes to a random colour"]],
  ["night", "Anti-poisoning at night", ["Normal (full brightness)","Dimmed at night","Off at night"]]
];
function antiRow([key,label,options]) {
  const list = options.map((option,i) => `<option value="${i}">${option}</option>`).join("");
  return `<div class="anti-row" id="anti-row-${key}">
    <label for="anti-${key}">${label}</label>
    <div class="anti-choice"><select id="anti-${key}" disabled>${list}</select>
    ${key === "pattern" ? '<button type="button" id="anti-run" disabled>Run Now</button>' : ""}</div>
  </div>`;
}
const antiPanel = `
  <details class="panel" id="anti">
    <summary>
      <span class="panel-icon">${icon("bolt")}</span><h3>Anti-poisoning</h3><span class="chev" aria-hidden="true"></span>
      <span class="anti-description">Cycles the digits in each tube to reduce uneven wear and help prevent cathode poisoning.</span>
    </summary>
    <div class="panel-body">
      <div id="anti-form" hidden>
        <div class="anti-row">${toggle("anti-enabled","Use tube anti-poisoning")}</div>
        ${antiMenus.map(antiRow).join("")}
      </div>
      <div class="panel-foot" id="anti-footer">
        <span id="anti-status" role="status">Waiting for the clock</span>
        <div id="anti-actions" class="actions" hidden>
          <button type="button" class="button quiet" id="anti-discard">Discard</button>
          <button type="button" class="button primary" id="anti-apply">Apply Changes</button>
        </div>
      </div>
    </div>
  </details>`;

const overrides = `
  <div class="actions top-actions">${button("date","Show date")}${button("temperatureScreen","Show temperature")}${button("clear","Clear override")}</div>
  <form id="override-form" class="form" novalidate>
    <div class="fields">
      <label class="field" for="digits">Number to display<input id="digits" type="text" inputmode="decimal" maxlength="7" autocomplete="off" spellcheck="false" disabled><small>Up to six digits, or up to four with one or two decimal places.</small></label>
      <label class="field" for="hold">Display duration (s)<input id="hold" type="number" min="0" max="254" step="1" disabled><small>Enter 0 to hold, or 2–254 seconds.</small></label>
    </div><div class="actions"><button class="button primary" type="submit" disabled>Show number</button>${button("saveDisplay","Save values only","quiet")}</div>
  </form>`;

const countdown = `
  <form id="timer-form" class="form" novalidate><div class="timing">
    <label class="field" for="duration">Timer duration<input id="duration" type="text" maxlength="8" autocomplete="off" spellcheck="false" disabled><small>HH:MM:SS, MM:SS or seconds.</small></label>
    <div class="field"><span>Timer at last reply</span><strong class="reply" data-value="timerReply">—</strong></div>
  </div><div class="actions">
    <button type="submit" class="button primary" disabled>Start timer</button>${button("pause","Pause")}${button("resume","Resume")}${button("stop","Stop")}${button("saveTimer","Save duration only","quiet")}
  </div></form><div class="panel-foot">${button("buzzer","Test buzzer","quiet")}</div>`;

const deviceFields = [
  ["Model Name","modelName"], ["Serial Number","serial"],
  ["Hardware Version","hw"], ["Firmware Version","fw"],
  ["Bootloader Version","boot"], ["Run Mode","runMode"],
  ["Event Log Flash Cycles","logErases"], ["Settings Flash Cycles","settingsErases"],
  ["Unique ID","uid"], ["Total Events","events"],
  ["Last Event","lastEvent"]
];
const liveFields = [
  ["HV Voltage","hv"], ["HV Setpoint","target"], ["HV Drive","drive"],
  ["HV Status","hvStatus"], ["Current","current"], ["Gate Sense","gate"],
  ["USB Voltage","usbV"], ["5V Max","max5"], ["5V Min","min5"],
  ["Light Sensor","sensorVoltage"], ["Night Threshold","threshold"], ["ALS Comp","compensation"],
  ["CPU Voltage","cpu"], ["Loop Timer","loopTime"], ["Loop Max","loopMax"],
  ["Vref Offset","reference"], ["Temp Cal","cal"], ["Temperature","sensorTemp"],
  ["Warmup","warm"], ["Buttons","buttons"], ["Clock Cal","trim"],
  ["RTC DIV","div"], ["RTC FDIV","fdiv"], ["OSC Tune","osc"],
  ["Ambient Light","ambient"]
];
const displayFields = [
  ["Blanking","blanking"], ["On/Off Timer","timerActive"], ["Day/Night","mode"],
  ["Extra Bright","extra"], ["Throttle","throttle"], ["Previous Throttle","previous"],
  ["Display On-time","onTime"], ["Colon On-time","colon"], ["Display Period","displayPeriod"],
  ["Actual LED RGB","actualRGB"], ["Static Dim","staticDim"], ["Cycler Dim","cycleDim"],
  ["Display power","power"]
];
function grid(fields) {
  return `<dl class="measurement-grid">${fields.map(([label,key]) => fact(label,key)).join("")}</dl>`;
}
const readings = `
  <div class="measurement-actions">
    <button type="button" class="button" id="high-speed" aria-pressed="false" disabled>${icon("speed")}High Speed</button>
  </div>
  ${grid(liveFields)}
  <h4>Display and LEDs</h4>
  ${grid(displayFields)}
  <div class="sampling-line"><span>Sampling</span><span data-value="readings">—</span></div>
  <div class="panel-foot">${button("refresh","Refresh readings","","sync")}${button("live","Live readings for 60 s","quiet")}</div>`;

const system = `
  <div class="split info-pair"><section><h4>Network time</h4><dl class="facts single">
    ${fact("NTP server","ntp")}${fact("NTP status","ntpStatus")}${fact("Last NTP sample","ntpSample")}${fact("Clock sync status","syncStatus")}
  </dl></section><section><h4>Device</h4><dl class="facts single">
    ${fact("Clock hardware","hardware")}${fact("Clock firmware","firmware")}${fact("Bridge version","version")}${fact("S3 IP address","ip")}
  </dl></section></div><div class="panel-foot">${button("restart","Restart S3","quiet")}</div>`;

document.querySelector("esp-app").innerHTML = `
<a href="#overview" class="skip">Skip to clock</a>
<header class="topbar"><div class="top-inner"><a href="#overview" class="brand" aria-label="NixieSync overview"><span class="brand-glyph" aria-hidden="true"><i></i><i></i><i></i></span>Nixie<span>Sync</span></a>
<nav aria-label="Sections"><a href="#overview">Overview</a><a href="#controls">Controls</a><a href="#device">Diagnostics</a></nav>
<div class="status" id="bridge-led" role="status"><i></i><span>Connecting</span></div></div></header>
<main id="overview">
  <div class="page-heading"><div class="title-line"><h1>Clock overview</h1><span class="model">NIX6</span></div>
    <div id="usb-led" class="link-state"><i></i><span>Checking USB</span></div></div>
  <section class="console" aria-label="Time and synchronisation"><div class="face">
    <div class="face-top"><h2 id="time-label">Clock time <span id="day-period"></span></h2><span id="zone">—</span></div>
    <div class="tubes" role="img" id="clock-face" aria-label="Time unavailable">${lampFace()}</div>
    <p id="calendar">Waiting for the clock</p>
  </div><div class="sync-box"><h2>Last verified sync</h2><div class="verified" id="verified">—</div>
    <span id="verified-date"></span>
    <div class="sync-action">${button("sync","Sync now","primary","sync")}</div></div></section>
  <div class="strip">${sensorTile("thermometer","Temperature","temperature")}${sensorTile("sun","Ambient light","ambient")}${sensorTile("mode","Light mode","mode")}</div>
  <section id="controls" class="section"><h2 class="section-title">Clock controls</h2>
    ${preferences}
    ${nightPanel}
    ${coloursPanel}
    ${panel("lighting","lamp","Display & backlight","p-lighting",lighting,true)}
    ${antiPanel}
    ${weeklyPanel}
    ${panel("override","digits","Display override","p-override",overrides)}
    ${panel("countdown","timer","Countdown & buzzer","p-timer",countdown)}
    <div class="last-action"><span>Last clock action</span><output data-value="receipt">—</output></div>
  </section>
  <section id="device" class="section"><h2 class="section-title">Diagnostics</h2>
    ${panel("clock-details","chip","Device details","p-details",grid(deviceFields))}
    ${panel("sensors","readings","Live measurements","p-sensors",readings)}
    ${panel("network","chip","Bridge & network time","p-network",system)}
  </section>
  <div id="notice" role="status" aria-live="polite" aria-atomic="true" hidden></div>
</main>`;

function paintIcon(canvas, key) {
  if (canvas.dataset.painted === key) return;
  canvas.dataset.painted = key;
  const ctx = canvas.getContext("2d");
  ctx.setTransform(2,0,0,2,0,0);
  ctx.clearRect(0,0,24,24);
  ctx.strokeStyle = getComputedStyle(canvas).color;
  ctx.lineWidth = 1.65;
  ctx.lineJoin = ctx.lineCap = "round";
  ctx.stroke(new Path2D(iconPaths[key]));
}
for (const canvas of document.querySelectorAll("[data-icon]")) paintIcon(canvas,canvas.dataset.icon);
/* Clock face. Each cathode uses a single wire path. All six values come from the S3. */
const numerals = [
  "M31 9C12 8 9 26 9 45C9 66 14 81 31 81C49 81 53 63 53 44C53 25 49 9 31 9Z",
  "M16 28L32 10V80 M20 80H45",
  "M10 27C11 16 19 9 31 9C44 9 52 17 52 29C52 39 44 47 35 55L11 79H53",
  "M10 18C16 12 23 9 32 9C45 9 52 17 51 28C50 36 42 42 30 44C45 43 53 51 53 62C53 74 44 81 31 81C20 81 13 76 9 69",
  "M43 80V10L7 59H55",
  "M50 10H16L12 43C18 39 24 37 31 37C45 37 53 46 53 59C53 72 44 81 31 81C20 81 13 76 8 70",
  "M47 13C43 10 39 9 34 9C18 9 9 26 9 51C9 71 17 81 31 81C44 81 53 72 53 59C53 46 44 38 32 38C23 38 15 42 10 50",
  "M8 10H54L24 80",
  "M31 44C45 40 51 32 51 25C51 15 42 9 31 9C19 9 11 16 11 26C11 34 18 40 31 44C45 49 53 56 53 64C53 74 44 81 31 81C18 81 9 74 9 64C9 55 16 49 31 44Z",
  "M15 76C19 79 24 81 29 81C46 81 53 64 53 39C53 20 45 9 32 9C18 9 10 19 10 31C10 43 19 52 31 52C40 52 48 48 52 41"
].map(spec => new Path2D(spec));
const bulbs = [...document.querySelectorAll("[data-tube]")];
function drawDigit(canvas, digit) {
  if (canvas.dataset.shown === digit) return;
  canvas.dataset.shown = digit;
  const g = canvas.getContext("2d");
  g.setTransform(1,0,0,1,0,0);
  g.clearRect(0,0,canvas.width,canvas.height);
  g.setTransform(1.55,0,0,1.55,0,0);
  g.lineJoin = g.lineCap = "round";
  g.lineWidth = .8;
  g.strokeStyle = "#63514764";
  for (const path of numerals) g.stroke(path);
  if (!digit) return;
  const path = numerals[Number(digit)];
  g.shadowColor = "#ff6d24";
  g.shadowBlur = 9;
  g.lineWidth = 4.8;
  g.strokeStyle = "#db682d";
  g.stroke(path);
  g.shadowBlur = 2;
  g.lineWidth = 1.9;
  g.strokeStyle = "#ffdeb0";
  g.stroke(path);
  g.shadowBlur = 0;
}

const state = new Map();
const byEntity = new Map(Object.entries(entities).map(([key, id]) => [id, key]));
const fieldEdits = new Set();
const changingRange = new Set();
const bindings = new Map();
for (const node of document.querySelectorAll("[data-value]")) {
  const key = node.dataset.value;
  if (!bindings.has(key)) bindings.set(key, []);
  bindings.get(key).push(node);
}
const wallDate = new Intl.DateTimeFormat(undefined, {weekday:"long", day:"numeric", month:"long", year:"numeric", timeZone:"UTC"});
const syncDate = new Intl.DateTimeFormat(undefined, {day:"numeric", month:"short", year:"numeric", timeZone:"UTC"});
let connected = false;
let generation = 0;
let busy = false;
let stream;
let lastContact = 0;
let awaiting = null;
let noticeTimeout;
function stamp(raw) {
  const m = /^(\d{4})-(\d\d)-(\d\d) (\d\d:\d\d:\d\d) (\S+)$/.exec(raw);
  return m && {date: new Date(Date.UTC(+m[1], Number(m[2])-1, +m[3])), time:m[4], zone:m[5]};
}
function put(node, text) {
  if (node.textContent !== text) node.textContent = text;
}
function tone(node, text, type) {
  node.dataset.tone = type;
  put(node.querySelector("span"),text);
}
function clearNotice() {
  clearTimeout(noticeTimeout);
  $("notice").hidden = true;
}
function notice(message, error = false, source = "") {
  clearTimeout(noticeTimeout);
  const box = $("notice");
  box.textContent = message;
  box.dataset.error = String(error);
  box.dataset.source = source;
  box.hidden = false;
  noticeTimeout = setTimeout(clearNotice, error ? 9000 : 5500);
}
const raw = key => state.get(key)?.value;
const usbReady = () => connected && raw("usb") === true;

function requestId() {
  return (crypto.getRandomValues(new Uint32Array(1))[0] || 1).toString(16).padStart(8,"0");
}

// One draft for the entire week. Day changes are local, including when one
// of the two timers is still incomplete. Slot 96 means no time is set.
const weekTabs = [...$("weekly-days").querySelectorAll("button")];
const weekFields = [...$("weekly-fields").querySelectorAll("button,input,select")];
let weekDay = 0, weekBase = "", weekSession = "", weekPending = null;
let weekTimers = [], weekConflict = false, weekMessage = "", weekError = false;
const validWeek = s => typeof s === "string" && /^[01](?:[0-8]\d|9[0-6]){28}$/.test(s);
function loadWeek(values) {
  weekBase = values;
  $("weekly-power").value = values[0];
  weekTimers = Array.from({length:14},(_,i) => {
    const pair = values.slice(1+4*i,5+4*i);
    return {enabled:pair !== "9696",on:+pair.slice(0,2),off:+pair.slice(2)};
  });
}
function weekEdit() {
  let values = $("weekly-power").value, issue = "";
  const days = new Set();
  for (const [i,timer] of weekTimers.entries()) {
    const {enabled,on,off} = timer;
    const original = weekBase.slice(1+4*i,5+4*i);
    const pair = enabled ? String(on).padStart(2,"0") + String(off).padStart(2,"0") : "9696";
    values += pair;
    if (pair === original && enabled === (original !== "9696")) continue;
    const day = Math.floor(i/2);
    days.add(day);
    if (enabled && !issue) {
      const name = weekdays[day] + " timer " + (i%2 ? "B" : "A");
      if (on === 96 || off === 96) issue = "Choose both times for " + name + ".";
      else if (on === off) issue = "Choose different on and off times for " + name + ".";
    }
  }
  return {values,days,issue,dirty:!!weekBase && (days.size > 0 || values !== weekBase)};
}
function renderWeekly() {
  const known = usbReady() && !!weekBase;
  const ready = known && !busy && !weekPending;
  const {days,dirty,issue} = weekEdit();
  $("weekly-fields").hidden = !known;
  for (const field of weekFields) field.disabled = !ready;
  if (known) {
    for (const [i,tab] of weekTabs.entries()) {
      tab.tabIndex = i === weekDay ? 0 : -1;
      tab.setAttribute("aria-selected",String(i === weekDay));
      tab.setAttribute("aria-label",weekdays[i] + (days.has(i) ? ", edited" : ""));
      tab.dataset.edited = String(days.has(i));
    }
    $("weekly-day").setAttribute("aria-labelledby",weekTabs[weekDay].id);
    for (let i=0; i<2; i++) {
      const timer = weekTimers[2*weekDay+i];
      $("weekly-enabled-"+i).checked = timer.enabled;
      $("weekly-times-"+i).hidden = !timer.enabled;
      $("weekly-on-"+i).value = timer.on;
      $("weekly-off-"+i).value = timer.off;
    }
  }
  $("weekly-actions").hidden = !(dirty || weekConflict);
  $("weekly-apply").disabled = !ready || !dirty || !!issue || weekConflict;
  $("weekly-discard").disabled = !!weekPending || !usbReady();
  $("weekly-retry").hidden = !usbReady() || known || !!weekPending;
  const status = !usbReady() ? "Waiting for the clock" :
    weekPending ? (weekPending.action === "R" ? "Reading schedule…" : "Saving and verifying…") :
    weekConflict ? "Schedule changed in another tab. Discard your edits to reload." :
    issue || weekMessage || (dirty ? "Apply saves all changes for the week." : "");
  $("weekly-status").dataset.error = String(weekConflict || !!issue || weekError);
  put($("weekly-status"),status);
  $("weekly-footer").hidden = known && !dirty && !status;
}
function resetWeekly(message = "") {
  clearTimeout(weekPending?.timer);
  weekPending = null;
  weekBase = weekSession = "";
  weekTimers = [];
  weekConflict = false;
  weekMessage = message;
  weekError = !!message;
  renderWeekly();
}
function sendWeekly(action) {
  if (!usbReady() || weekPending) return;
  const id = requestId();
  let value = "W" + action + id;
  const {values,issue,dirty} = weekEdit();
  if (action === "R") {
    resetWeekly();
  } else {
    if (action !== "A" || busy || weekConflict || !dirty || issue || !weekSession || !validWeek(values)) return;
    value += weekSession + weekBase + values;
  }
  const fail = () => {
    if (weekPending?.id === id) resetWeekly("No confirmed reply. Read again to check the schedule.");
  };
  weekPending = {id,action,values,timer:setTimeout(fail,15000)};
  renderWeekly();
  // Keep the full baseline and draft out of the URI and Digest header.
  request("weeklyCommand","set",new URLSearchParams({value}),generation).catch(fail);
}
function acceptWeekly(value) {
  if (!usbReady()) return;
  let data;
  try { data = JSON.parse(value); } catch { return; }
  const token = s => typeof s === "string" && /^[0-9a-f]{8}$/.test(s) && s !== "00000000";
  if (!data || !token(data.id) || !token(data.session) || ![0,1].includes(data.ok) ||
      typeof data.message !== "string" || (data.values !== "" && !validWeek(data.values))) return;
  if (weekPending?.id !== data.id) {
    if (weekPending || !weekBase || data.session !== weekSession || !data.values || data.values === weekBase) return;
    if (weekEdit().dirty || weekConflict) {
      weekConflict = true;
      renderWeekly();
      return;
    }
    weekMessage = "Updated from the clock.";
    weekError = false;
  } else {
    const {action,values} = weekPending;
    if (action === "A" && data.session !== weekSession) {
      resetWeekly("Clock connection changed. Read the schedule again.");
      return;
    }
    clearTimeout(weekPending.timer);
    weekPending = null;
    if (!data.values) {
      resetWeekly(data.message || "Schedule unavailable. Read again to check the clock.");
      return;
    }
    weekMessage = data.message;
    weekError = !data.ok;
    if (data.ok && action === "A" && values !== data.values) {
      weekMessage = "Schedule could not be verified. Check the clock.";
      weekError = true;
    }
  }
  weekSession = data.session;
  loadWeek(data.values);
  weekConflict = false;
  renderWeekly();
}
function openWeekly() {
  if ($("on-off-timer").open && usbReady() && !weekPending && !weekEdit().dirty) sendWeekly("R");
}
$("on-off-timer").addEventListener("toggle",openWeekly);
$("weekly-retry").addEventListener("click",() => sendWeekly("R"));
$("weekly-discard").addEventListener("click",() => sendWeekly("R"));
$("weekly-apply").addEventListener("click",() => sendWeekly("A"));
for (const [day,tab] of weekTabs.entries()) {
  tab.addEventListener("click",() => { weekDay = day; renderWeekly(); });
  tab.addEventListener("keydown",event => {
    const next = {ArrowLeft:(day+6)%7,ArrowRight:(day+1)%7,Home:0,End:6}[event.key];
    if (next === undefined) return;
    event.preventDefault();
    weekDay = next;
    renderWeekly();
    weekTabs[next].focus();
  });
}
$("weekly-fields").addEventListener("change",() => {
  if (!weekBase || weekPending) return;
  for (let i=0; i<2; i++) {
    const timer = weekTimers[2*weekDay+i];
    timer.enabled = $("weekly-enabled-"+i).checked;
    timer.on = +$("weekly-on-"+i).value;
    timer.off = +$("weekly-off-"+i).value;
  }
  weekError = false;
  weekMessage = "";
  renderWeekly();
});

// The preview is entirely local. Never source a profile from the live RGB light.
const colourFields = [...$("colours-fields").querySelectorAll("input,select")];
let colourBase = "", colourSession = "", colourPending = null, colourConflict = false;
let colourMessage = "", colourError = false;
function validColours(s) {
  return typeof s === "string" && /^(?:[0-2]\d|3[01]){3}(?:[0-7](?:[0-2]\d|3[01])){3}$/.test(s);
}
function fillColours(s) {
  for (let i=0; i<3; ++i) {
    $("custom-"+i).value = Number(s.slice(2*i,2*i+2));
    $("screen-"+i).value = s[6+3*i];
    $("screen-level-"+i).value = Number(s.slice(7+3*i,9+3*i));
  }
}
function colourValues() {
  const pair = id => $(id).value.padStart(2,"0");
  return channels.map((_,i) => pair("custom-"+i)).join("") +
    screens.map((_,i) => $("screen-"+i).value + pair("screen-level-"+i)).join("");
}
function previewColours() {
  const hex = "#" + channels.map((_,i) => {
    const value = $("custom-"+i).value;
    put($("custom-"+i+"-out"),value);
    put($("screen-level-"+i+"-out"),$("screen-level-"+i).value + " / 31");
    return Math.round(+value * 255 / 31).toString(16).padStart(2,"0");
  }).join("").toUpperCase();
  $("colour-swatch").style.backgroundColor = hex;
  put($("colour-hex"),hex);
}
function renderColours() {
  const known = usbReady() && !!colourBase;
  const ready = known && !busy && !colourPending;
  const dirty = known && colourValues() !== colourBase;
  $("colours-fields").hidden = !known;
  for (const field of colourFields) field.disabled = !ready;
  $("colours-actions").hidden = !(dirty || colourConflict);
  $("colours-apply").disabled = !ready || !dirty || colourConflict;
  $("colours-discard").disabled = !!colourPending || !usbReady();
  $("colours-retry").hidden = !usbReady() || known || !!colourPending;
  const status = !usbReady() ? "Waiting for the clock" :
    colourPending ? (colourPending.action === "R" ? "Reading saved colours…" : "Saving and verifying…") :
    colourConflict ? "Colours changed in another tab. Discard your edits to reload." :
    colourMessage || (dirty ? "Preview only. Apply to save these colours." : "");
  $("colours-status").dataset.error = String(colourConflict || colourError);
  put($("colours-status"),status);
  $("colours-footer").hidden = known && !dirty && !status;
}
function resetColours(message = "") {
  clearTimeout(colourPending?.timer);
  colourPending = null;
  colourSession = colourBase = "";
  colourConflict = false;
  colourMessage = message;
  colourError = !!message;
  renderColours();
}
function sendColours(action) {
  if (!usbReady() || colourPending) return;
  const id = requestId();
  let value = "L" + action + id;
  const desired = colourValues();
  if (action === "R") {
    resetColours();
  } else {
    if (action !== "A" || busy || colourConflict || !colourBase || !colourSession ||
        desired === colourBase || !validColours(desired)) return;
    value += colourSession + colourBase + desired;
  }
  const fail = () => {
    if (colourPending?.id === id) resetColours("No confirmed reply. Read again to check the clock.");
  };
  colourPending = {id,action,desired,timer:setTimeout(fail,15000)};
  renderColours();
  request("coloursCommand","set",{value},generation).catch(fail);
}
function acceptColours(value) {
  if (!usbReady()) return;
  let data;
  try { data = JSON.parse(value); } catch { return; }
  const token = s => typeof s === "string" && /^[0-9a-f]{8}$/.test(s) && s !== "00000000";
  if (!data || !token(data.id) || !token(data.session) || ![0,1].includes(data.ok) ||
      typeof data.message !== "string" || (data.values !== "" && !validColours(data.values))) return;
  if (colourPending?.id !== data.id) {
    // A peer's read or verified save must never overwrite a local edit.
    if (colourPending || !colourBase || data.session !== colourSession ||
        !data.values || data.values === colourBase) return;
    if (colourValues() !== colourBase) {
      colourConflict = true;
      renderColours();
      return;
    }
    colourMessage = "Updated from the clock.";
    colourError = false;
  } else {
    const {action,desired} = colourPending;
    if (action === "A" && data.session !== colourSession) {
      resetColours("Clock connection changed. Read the settings again.");
      return;
    }
    clearTimeout(colourPending.timer);
    colourPending = null;
    colourMessage = data.message;
    colourError = !data.ok;
    if (data.ok && (!data.values || (action === "A" && desired !== data.values))) {
      colourMessage = "Colours could not be verified. Check the clock.";
      colourError = true;
    }
  }
  colourBase = data.values;
  colourSession = data.session;
  colourConflict = false;
  if (colourBase) {
    fillColours(colourBase);
    previewColours();
  }
  renderColours();
}
function openColours() {
  if ($("led-colours").open && usbReady() && !colourPending &&
      (!colourBase || colourBase === colourValues())) sendColours("R");
}
$("led-colours").addEventListener("toggle",openColours);
$("colours-retry").addEventListener("click",() => sendColours("R"));
$("colours-discard").addEventListener("click",() => sendColours("R"));
$("colours-apply").addEventListener("click",() => sendColours("A"));
for (const field of colourFields) {
  field.addEventListener(field.type === "range" ? "input" : "change",() => {
    colourMessage = "";
    colourError = false;
    previewColours();
    renderColours();
  });
}

// The clock owns these settings. Opening the panel and sampling light are
// read-only operations. Only Apply submits the original and edited values.
const nightFields = [...$("night-fields").querySelectorAll("input,select,button")];
let nightBase = "", nightSession = "", nightPending = null, nightConflict = false;
let nightMessage = "", nightError = false;
function validNight(s) {
  return typeof s === "string" && /^[0-7]{2}[0-3]\d{3}[01]\d{4}[01]{2}$/.test(s) &&
    Number(s.slice(3,6)) <= 255 && Number(s.slice(7,9)) <= 96 && Number(s.slice(9,11)) <= 96;
}
function fillNight(s) {
  const set = (key,value) => { $("night-"+key).value = value; };
  set("day",Number(s[0])+1);
  set("level",Number(s[1])+1);
  set("led",s[2]);
  $("night-threshold").min = s.slice(3,6) === "000" ? "0" : "1";
  set("threshold",Number(s.slice(3,6)));
  set("method",s[6]);
  set("start",Number(s.slice(7,9)));
  set("end",Number(s.slice(9,11)));
  $("pref-auto-display").checked = s[11] === "1";
  $("pref-auto-led").checked = s[12] === "1";
}
function nightValues() {
  if (!nightBase) return "";
  const fixed = $("night-method").value === "1";
  // Keep dormant times and thresholds untouched, including unset values.
  const times = fixed ? ["night-start","night-end"].map(id => $(id).value.padStart(2,"0")).join("") :
    nightBase.slice(7,11);
  const threshold = fixed ? nightBase.slice(3,6) : $("night-threshold").value.padStart(3,"0");
  return String(+$("night-day").value-1) + String(+$("night-level").value-1) + $("night-led").value +
    threshold + Number(fixed) + times + Number($("pref-auto-display").checked) + Number($("pref-auto-led").checked);
}
function nightIssue(value) {
  if (nightConflict) return "Settings changed in another tab. Discard your edits to reload.";
  if (!validNight(value)) return "Check the selected values.";
  if (value[6] === "1" && value.slice(6,11) !== nightBase.slice(6,11)) {
    const a = value.slice(7,9), b = value.slice(9,11);
    if (a === "96" || b === "96") return "Choose a start and end time.";
    if (a === b) return "Choose different start and end times.";
  }
  return "";
}
function renderNight() {
  const known = usbReady() && !!nightBase, ready = known && !nightPending && !busy;
  const value = nightValues(), dirty = known && value !== nightBase;
  const issue = known ? nightIssue(value) : "";
  $("night-fields").hidden = !known;
  for (const input of nightFields) input.disabled = !ready;
  if (known) {
    $("night-schedule").hidden = value[6] !== "1";
    $("night-ambient").hidden = value[6] === "1";
    $("night-hint").hidden = value.slice(11) === "00" || value[0] > value[1];
    for (const key of ["day","level","threshold"]) {
      const input = $("night-"+key);
      const label = key !== "threshold" ? input.value + " / 8" :
        +input.value ? numbers[3].format(+input.value/100) + " V" : "Unset";
      put($("night-"+key+"-out"),label);
      input.setAttribute("aria-valuetext",label);
    }
  }
  $("night-actions").hidden = !(dirty || nightConflict);
  $("night-apply").disabled = !ready || !dirty || !!issue;
  $("night-discard").disabled = !!nightPending || !usbReady();
  $("night-retry").hidden = !usbReady() || known || !!nightPending;
  const progress = {R:"Reading saved settings…",M:"Measuring light…",A:"Saving and verifying…"};
  const status = !usbReady() ? "Waiting for the clock" : nightPending ? progress[nightPending.action] :
    issue || nightMessage || (dirty ? "Changes are ready to apply." : "");
  $("night-status").dataset.error = String(!nightPending && (!!issue || nightError));
  put($("night-status"),status);
  $("night-footer").hidden = !dirty && !status && known;
}
function resetNight() {
  clearTimeout(nightPending?.timer);
  nightPending = null;
  nightBase = nightSession = nightMessage = "";
  nightConflict = nightError = false;
  renderNight();
}
function nightFailed(id,message) {
  if (nightPending?.id !== id) return;
  const action = nightPending.action;
  clearTimeout(nightPending.timer);
  nightPending = null;
  if (action !== "M") nightBase = nightSession = "";
  nightError = true;
  nightMessage = message;
  renderNight();
}
function sendNight(action) {
  if (!usbReady() || nightPending) return;
  const id = requestId();
  let value = "N" + action + id;
  const desired = nightValues();
  if (action === "R") {
    nightBase = nightSession = "";
    nightConflict = false;
  } else {
    if (!nightBase || !nightSession || busy) return;
    value += nightSession;
    if (action === "M" && $("night-method").value !== "0") return;
    if (action === "A") {
      if (nightIssue(desired) || desired === nightBase) return;
      value += nightBase + desired;
    }
  }
  nightMessage = "";
  nightError = false;
  nightPending = {id,action,desired,timer:setTimeout(() =>
    nightFailed(id,"No confirmed reply. Check the current settings before retrying."),15000)};
  renderNight();
  request("nightCommand","set",{value},generation).catch(error => nightFailed(id,error.message));
}
function acceptNight(value) {
  if (!usbReady()) return;
  let data;
  try { data = JSON.parse(value); } catch { return; }
  if (!data || !/^[0-9a-f]{8}$/.test(data.id) || !/^[0-9a-f]{8}$/.test(data.session) ||
      data.session === "00000000" || ![0,1].includes(data.ok) || typeof data.message !== "string" ||
      (data.values !== "" && !validNight(data.values)) || !Number.isInteger(data.mv)) return;
  if (nightPending?.id !== data.id) {
    // A read in another tab must not replace a local draft.
    if (nightPending || !nightBase || data.session !== nightSession || !data.values || data.values === nightBase) return;
    if (nightValues() !== nightBase) nightConflict = true;
    else {
      nightBase = data.values;
      fillNight(nightBase);
      nightMessage = "Updated from the clock.";
      nightError = nightConflict = false;
    }
    renderNight();
    return;
  }
  const {action,desired} = nightPending;
  if (action !== "R" && data.session !== nightSession) return;
  clearTimeout(nightPending.timer);
  nightPending = null;
  nightError = !data.ok;
  nightMessage = data.message;
  if (action === "M") {
    if (data.ok && unsigned(data.mv,65535)) {
      const threshold = Math.min(255,Math.max(1,Math.round(data.mv/10)));
      $("night-threshold").value = threshold;
      nightMessage = "Measured " + numbers[3].format(data.mv/1000) + " V. " +
        (data.mv > 2550 || data.mv < 10 ? "Clamped to the available range. " : "") +
        (nightValues() === nightBase ? "Threshold unchanged." : "Review the threshold before applying.");
    } else if (data.ok) {
      nightError = true;
      nightMessage = "Invalid light sample. No settings changed.";
    }
  } else {
    nightSession = data.session;
    nightBase = data.values;
    nightConflict = false;
    if (nightBase) fillNight(nightBase);
    if (data.ok && (!nightBase || (action === "A" && desired !== nightBase))) {
      nightError = true;
      nightMessage = "Settings could not be verified. Check the clock.";
    }
  }
  renderNight();
}
function openNight() {
  if ($("night-mode").open && usbReady() && !nightPending &&
      (!nightBase || nightBase === nightValues())) sendNight("R");
}
$("night-mode").addEventListener("toggle",openNight);
$("night-retry").addEventListener("click",() => sendNight("R"));
$("night-discard").addEventListener("click",() => sendNight("R"));
$("night-apply").addEventListener("click",() => sendNight("A"));
$("night-measure").addEventListener("click",() => sendNight("M"));
for (const field of nightFields) {
  if (field.tagName === "BUTTON") continue;
  field.addEventListener(field.type === "range" ? "input" : "change",() => {
    if (field.id === "night-method" && nightBase) {
      // Switching methods discards edits to the side that is now hidden.
      if (field.value === "1") $("night-threshold").value = Number(nightBase.slice(3,6));
      else {
        $("night-start").value = Number(nightBase.slice(7,9));
        $("night-end").value = Number(nightBase.slice(9,11));
      }
    }
    nightMessage = "";
    nightError = false;
    renderNight();
  });
}

// Anti-poisoning edits are local until Apply. Run and Stop carry the clock's
// current settings as well, so Run never uses an unapplied form.
const antiSelects = antiMenus.map(([key]) => $("anti-" + key));
let antiBase = "", antiSession = "", antiPending = null, antiStop = false;
let antiMessage = "", antiError = false;
function antiValues() {
  return Number($("anti-enabled").checked) + antiSelects.map(node => node.value).join("");
}
function fillAnti(values) {
  $("anti-enabled").checked = values[0] === "1";
  antiSelects.forEach((node,i) => { node.selectedIndex = values ? Number(values[i+1]) : -1; });
}
function resetAnti() {
  clearTimeout(antiPending?.timeout);
  antiPending = null;
  antiBase = antiSession = antiMessage = "";
  antiStop = antiError = false;
  fillAnti("");
  renderAnti();
}
function renderAnti() {
  const ready = usbReady() && !antiPending && !busy;
  const dirty = !!antiBase && antiBase !== antiValues();
  const enabled = $("anti-enabled").checked;
  const edit = ready && !!antiBase && !antiStop;
  $("anti-form").hidden = !usbReady() || !(antiBase || antiStop);
  $("anti-enabled").disabled = !edit;
  for (const [key] of antiMenus) {
    $("anti-row-"+key).hidden = !enabled && !(key === "pattern" && antiStop);
    $("anti-"+key).disabled = !edit || !enabled;
  }
  const run = $("anti-run");
  put(run,antiStop ? "Stop" : "Run Now");
  run.dataset.stop = String(antiStop);
  run.disabled = !ready || !(antiStop ? antiSession : (enabled && antiBase && !dirty));
  $("anti-actions").hidden = !dirty;
  $("anti-apply").disabled = $("anti-discard").disabled = !edit;
  const line = !usbReady() ? "Waiting for the clock" :
    antiPending ? (antiPending.action === "R" ? "Reading from the clock…" : "Waiting for the clock…") :
    antiMessage || (dirty && enabled ? "Apply or discard changes before using Run Now." :
                    antiStop ? "Select Stop to end the manual run." : "");
  $("anti-status").dataset.error = String(antiError && !antiPending);
  put($("anti-status"),line);
  $("anti-footer").hidden = !dirty && !line;
}
function antiFailed(id,message) {
  if (antiPending?.id !== id) return;
  resetAnti();
  antiError = true;
  antiMessage = message + " Close and reopen this panel to read the clock again.";
  renderAnti();
}
function sendAnti(action) {
  if (antiPending || !usbReady()) return;
  const id = requestId();
  let value = "!" + action + id;
  if (action !== "R") {
    if (!antiSession || (action !== "S" && !antiBase)) return;
    value += antiSession;
    if (action !== "S") value += antiBase;
    if (action === "A") value += antiValues();
  }
  antiPending = {action, id, timeout:setTimeout(() => antiFailed(id,"No confirmed reply."),12000)};
  renderAnti();
  request("antiCommand","set",{value},generation).catch(error => antiFailed(id,error.message));
}
function acceptAnti(value) {
  if (!usbReady()) return;
  let data;
  try { data = JSON.parse(value); } catch { return; }
  if (!data || !/^[0-9a-f]{8}$/.test(data.id) || !/^[0-9a-f]{8}$/.test(data.session) ||
      ![0,1].includes(data.stop) || ![0,1].includes(data.ok) || typeof data.message !== "string" ||
      typeof data.values !== "string" || !/^(?:[01][0-3][0-3][01][0-2][0-2])?$/.test(data.values)) return;
  const own = antiPending?.id === data.id;
  if (!own) {
    // Never initialise a form from a cached event. Preserve local edits if a
    // second tab reads the same settings. A conflicting write is rechecked on USB.
    if (antiPending || !antiSession || !data.values || data.session !== antiSession) return;
    if (antiBase === data.values && antiStop === !!data.stop) return;
    if (antiBase && antiBase !== antiValues() && !data.stop) return;
  }
  clearTimeout(antiPending?.timeout);
  antiPending = null;
  antiSession = data.session;
  antiStop = !!data.stop;
  antiBase = data.values;
  antiError = own && !data.ok;
  antiMessage = own ? data.message : "";
  if (!antiBase && !antiStop) antiMessage += " Close and reopen this panel to try again.";
  fillAnti(antiBase);
  renderAnti();
}
function openAnti() {
  if ($("anti").open && usbReady() && !antiPending && (!antiBase || antiBase === antiValues()))
    sendAnti("R");
}

// Identifiers are local to this dashboard. Clear them when the clock goes away.
let deviceInfo = null;
const unsigned = (n, max) => Number.isInteger(n) && n >= 0 && n <= max;
const hexByte = n => "0x" + n.toString(16).toUpperCase().padStart(2,"0");
function parseDetails(value) {
  let d;
  try { d = JSON.parse(value); } catch { return null; }
  if (!d || ![d.hardware,d.firmware,d.boot,d.uid].every(v => typeof v === "string") ||
      ![d.serial,d.logErases,d.settingsErases,d.events].every(v => unsigned(v,65535)) ||
      !unsigned(d.last,255) || !/^[0-9A-F]{40}$/.test(d.uid) ||
      !/^[A-P](?:[0-9]|1[0-5])$/.test(d.hardware) ||
      ![d.firmware,d.boot].every(v => /^v[1-4]\.\d{1,2}$/.test(v))) return null;
  return d;
}
function fillGrid(fields, values) {
  for (const [,key] of fields) {
    const value = String(values?.[key] ?? "—");
    for (const node of bindings.get(key)) put(node,value);
  }
}
function renderDevice() {
  const d = usbReady() && deviceInfo;
  // The USB worker only accepts a NIX6 running its normal application.
  fillGrid(deviceFields,d ? {
    modelName:"NIX6", serial:d.serial, hw:d.hardware, fw:d.firmware,
    boot:d.boot, runMode:"APPLICATION", logErases:d.logErases,
    settingsErases:d.settingsErases, uid:d.uid, events:d.events,
    lastEvent:d.last ? hexByte(d.last) : "—"
  } : null);
  put($("p-details"),d ? d.hardware + " · " + d.firmware : "");
}

// All live values come from the same USB poll, including the overview tiles.
let latestSample = null;
let sampleExpiry, confirmSpeed;
function parseSample(value) {
  let data;
  try { data = JSON.parse(value); } catch { return null; }
  const ranges = {seq:[0,4294967295], temp:[-65535,65535], mv:[0,65535], night:[0,1],
    onTime:[0,65535], level:[0,8], power:[-1,1], r:[0,255], g:[0,255], b:[0,255]};
  if (![100,500,1000,15000].includes(data?.period)) return null;
  for (const [field,[min,max]] of Object.entries(ranges)) {
    if (!Number.isInteger(data[field]) || data[field]<min || data[field]>max) return null;
  }
  // A broken extension must never invalidate a good temperature or RGB reading.
  const group = (values, length, max) => Array.isArray(values) && values.length === length &&
    values.every(n => unsigned(n,max));
  const valid = group(data.hv,5,65535) && group(data.rail,5,65535) && group(data.als,2,65535) &&
    group(data.loop,2,4294967295) && group(data.rtc,4,255) &&
    group(data.display,5,65535) && [0,3,4].every(i => data.display[i] <= 255) &&
    unsigned(data.warm,255) && unsigned(data.buttons,255) &&
    Array.isArray(data.cal) && data.cal.length === 2 &&
    data.cal.every(n => Number.isInteger(n) && n >= -128 && n <= 127);
  data.extended = valid;
  if (!group(data.panel,4,255)) data.panel = null;
  return data;
}
function setSample(data) {
  clearTimeout(sampleExpiry);
  latestSample = data;
  if (data?.period === 100) clearTimeout(confirmSpeed);
  if (data) sampleExpiry = setTimeout(() => setSample(null), data.period + 3000);
  renderReadings();
}

// A tab requests faster polling only while its panel is visible. Serialise the
// requests so that a slow renewal cannot undo a subsequent change or close.
const tab = "@" + (crypto.getRandomValues(new Uint32Array(1))[0] || 1).toString(16).padStart(8,"0");
let viewMode = 0, sendingView = false, renewView;
async function sendView() {
  if (sendingView || !usbReady()) return;
  const mode = viewMode, session = generation;
  sendingView = true;
  try {
    await request("view","set",{value:tab + mode},session);
  } catch (error) {
    if (mode && mode === viewMode && session === generation) {
      notice(error.message,true);
      if (mode === 2) setView(1);
    }
  } finally {
    sendingView = false;
    if (mode !== viewMode || session !== generation) sendView();
  }
}
function setView(mode) {
  if (mode === viewMode) return;
  viewMode = mode;
  clearInterval(renewView);
  clearTimeout(confirmSpeed);
  if (mode) renewView = setInterval(sendView,5000);
  // A successful HTTP request only places the change on the worker queue.
  if (mode === 2) confirmSpeed = setTimeout(() => {
    setView(1);
    notice("The bridge did not confirm High Speed. Returning to normal readings.",true);
  },4500);
  renderReadings();
  sendView();
}
function checkPanel() {
  const open = usbReady() && $("sensors").open && !document.hidden;
  setView(open ? viewMode || 1 : 0);
}
function displayState(key) {
  const obj = state.get(key);
  if (!obj) return "—";
  if (key === "temperature") return temperature(obj.value,2);
  if (key === "ambient") return numbers[1].format(obj.value) + " %";
  if (key === "volts") return numbers[3].format(obj.value) + " V";
  if (key === "onTime") return numbers[0].format(obj.value);
  const val = obj.state ?? obj.value;
  return val === undefined || val === null || val === "" || val === "-" || val === "NA" ? "—" : String(val);
}
// The first authenticated dashboard provides only its IANA zone. Later
// browsers format dates locally without moving the clock to their own zone.
let settingZone = false;
async function initialiseZone() {
  const status = raw("zone");
  if (settingZone || !connected || !["pending","unsupported","storage-error"].includes(status)) return;
  let name;
  try { name = Intl.DateTimeFormat().resolvedOptions().timeZone; } catch {}
  if (!name || name.length > 63) {
    notice("This browser could not identify its time zone. Open the dashboard from a local device.",true);
    return;
  }
  const session = generation, channel = stream;
  settingZone = true;
  try {
    await request("zone","set",{value:name},session);
    for (let i=0; i<30; ++i) {
      await sleep(100);
      if (session !== generation) return;
      if (raw("zone") !== "pending" && raw("zone") !== "unsupported") break;
      if (i === 7 || i === 24) {
        const result = await request("zone","",{},session);
        if (session === generation && result.id === entities.zone) receive(result);
      }
    }
    if (["pending","unsupported","storage-error"].includes(raw("zone")))
      notice("The bridge could not save this browser’s time zone. Check the browser settings and reload.",true);
  } catch (error) {
    if (session === generation) notice(error.message,true);
  } finally {
    if (channel === stream) settingZone = false;
  }
}

const dayPeriods = new Intl.DateTimeFormat(undefined,{timeZone:"UTC",hour:"numeric",hour12:true});
const numbers = [0,1,2,3].map(places => new Intl.NumberFormat(undefined,{
  minimumFractionDigits:places,maximumFractionDigits:places,useGrouping:false
}));
let clock = null, formatPending = null, watchTimer, staleClock;
function temperature(celsius, places) {
  if (!Number.isFinite(celsius) || !clock?.unit) return "—";
  const value = clock.unit === "F" ? celsius * 1.8 + 32 : celsius;
  return numbers[places].format(value) + " °" + clock.unit;
}
function clockParts(time) {
  const hour = Number(time.slice(0,2)), twelve = clock?.hours === 12;
  const visible = String(twelve ? hour % 12 || 12 : hour);
  const text = (clock?.pad ? visible.padStart(2,"0") : visible) + time.slice(2);
  const period = twelve ? dayPeriods.formatToParts(new Date(Date.UTC(2000,0,1,hour)))
    .find(item => item.type === "dayPeriod")?.value || (hour < 12 ? "AM" : "PM") : "";
  return {text,period,full:period ? text + " " + period : text};
}
function calendarText(value) {
  const date = stamp(value);
  return date && clock?.hours ? syncDate.format(date.date) + " · " + clockParts(date.time).full + " · " + date.zone : value;
}
// The form is populated only from the clock. The overview continues to show
// verified settings, even while the user edits a different format below.
const prefKeys = ["hours","pad","order","interval","date","temperature","unit","colon","beep","volume"];
const prefInputs = prefKeys.map(key => [...document.querySelectorAll(`#pref-${key},[name="pref-${key}"]`)]);
let draft = null;
function livePrefs() {
  if (!usbReady() || !clock?.hours || typeof clock.prefs !== "string" || !/^[01]{3}[0-3][01]{3}[0-3][01]{2}$/.test(clock.prefs)) return "";
  const s = clock.prefs;
  return clock.hours === (s[0] === "1" ? 12 : 24) && clock.pad === +s[1] &&
    clock.unit === (s[6] === "1" ? "F" : "C") ? s : "";
}
function settingsIssue() {
  if (!draft) return "";
  if (draft.session !== clock?.session || draft.base !== livePrefs())
    return "Settings changed on the clock. Discard your edits to load the latest values.";
  const s = draft.values;
  if (s.slice(3,6) !== draft.base.slice(3,6) && s[3] !== "0" && s.slice(4,6) === "00")
    return "Select a screen to show, or choose Show time only.";
  return "";
}
function renderPreferences() {
  const live = livePrefs();
  const values = draft?.values || live;
  const issue = settingsIssue();
  const canEdit = !!live && !busy && !formatPending;
  for (const node of document.querySelectorAll(".pref-fields")) node.hidden = !live;
  for (const node of document.querySelectorAll(".pref-wait")) node.hidden = !!live;
  for (const [i,inputs] of prefInputs.entries()) {
    for (const input of inputs) {
      input.disabled = !canEdit;
      const value = values[i];
      if (input.type === "radio") input.checked = input.value === value;
      else if (input.type === "checkbox") input.checked = value === "1";
      else if (input.value !== value) input.value = value ?? "";
    }
  }
  $("pref-screens").hidden = !values || values[3] === "0";
  $("pref-volume-row").hidden = values[8] !== "1";
  $("pref-actions").hidden = !draft;
  $("pref-discard").disabled = !!formatPending;
  $("pref-apply").disabled = !canEdit || !draft || !!issue;
  $("pref-status").dataset.error = String(!!issue);
  const time = draft && draft.base.slice(0,3) !== draft.values.slice(0,3);
  const display = draft && draft.base.slice(3) !== draft.values.slice(3);
  const panels = time && display ? "both panels" : time ? "Time & Date" : "Display & Effects";
  put($("pref-status"), !draft ? "" : formatPending ? "Waiting for verification…" :
    !live ? "Waiting for the clock" : issue || "Unsaved changes in " + panels);
}
for (const [i,inputs] of prefInputs.entries()) {
  for (const input of inputs) input.addEventListener("change",() => {
    const live = livePrefs();
    if (!live || busy || formatPending) { renderPreferences(); return; }
    const base = draft?.base || live;
    const next = [...(draft?.values || live)];
    next[i] = input.type === "checkbox" ? String(Number(input.checked)) : input.value;
    // Do not overwrite hidden screen choices or volume with an abandoned edit.
    if (next[3] === "0") { next[4] = base[4]; next[5] = base[5]; }
    if (next[8] === "0") next[9] = base[9];
    const values = next.join("");
    draft = values === base ? null : {session:clock.session,base,values};
    renderPreferences();
  });
}
$("pref-discard").addEventListener("click",() => {
  if (!formatPending) { draft = null; renderPreferences(); }
});
$("pref-apply").addEventListener("click",savePreferences);

function renderClock() {
  const live = usbReady() && clock;
  const wall = live && clock.stamp && stamp(clock.stamp + " RTC");
  const show = wall && clock.power === 1 && !clock.blanked;
  const shown = show ? clockParts(wall.time) : null;
  const digits = shown ? shown.text.replaceAll(":","").padStart(6," ") : "";
  const face = $("clock-face");
  const zone = raw("zone");
  const failed = zone === "unsupported" || zone === "storage-error";
  put($("zone"),failed ? "Time zone unavailable" : !zone || zone === "pending" ? "Detecting time zone…" : zone);
  put($("day-period"),shown?.period || "");
  face.classList.toggle("lit",!!show);
  const status = live && clock.power === 0 ? "Display off" :
    live && clock.power === 1 && clock.blanked ? "Display blanked" : "Waiting for the clock";
  face.setAttribute("aria-label",show ? "Clock time " + shown.full : status);
  bulbs.forEach((node,i) => drawDigit(node,digits[i]?.trim() || ""));
  put($("calendar"),show ? wallDate.format(wall.date) : status);
  const last = stamp(raw("lastSync"));
  put($("verified"),last && clock?.hours ? clockParts(last.time).full : "—");
  put($("verified-date"),last ? syncDate.format(last.date) + " · " + last.zone : "");
  bindings.get("ntpSample")?.forEach(node => put(node,calendarText(displayState("ntpSample"))));
  renderPreferences();
}

function dropClock() {
  clearTimeout(staleClock);
  clock = null;
  renderClock();
  renderReadings();
}
function receiveClock(value) {
  let data;
  try { data = JSON.parse(value); } catch {}
  if (!usbReady() || !data || ![0,12,24].includes(data.hours) || ![-1,0,1].includes(data.power) ||
      ![0,1].includes(data.pad) || !["","C","F"].includes(data.unit) ||
      !/^[0-9a-f]{8}$/.test(data.session) || typeof data.stamp !== "string") {
    dropClock();
    return;
  }
  if (draft && draft.session !== data.session) draft = null;
  clock = data;
  if (weekSession && weekSession !== data.session) {
    resetWeekly();
    openWeekly();
  }
  if (colourSession && colourSession !== data.session) {
    resetColours();
    openColours();
  }
  clearTimeout(staleClock);
  staleClock = setTimeout(dropClock,4200);
  if (formatPending && data.id === formatPending.id && data.session === formatPending.session) {
    const confirmed = data.ok === 1 && livePrefs() === formatPending.values;
    draft = null;
    clearTimeout(formatPending.timer);
    formatPending = null;
    notice(!confirmed && data.ok ? "Settings could not be verified. Check the clock." :
      data.message || "Check the clock settings.",!confirmed);
  }
  renderClock();
  renderReadings();
}
function watchClock() {
  clearInterval(watchTimer);
  if (!usbReady() || document.hidden) return;
  const session = generation;
  const renew = () => request("clockRequest","set",{value:"watch"},session).catch(() => {
    if (session === generation) dropClock();
  });
  renew();
  watchTimer = setInterval(renew,10000);
}
function clearClock() {
  draft = null;
  clearInterval(watchTimer);
  clearTimeout(formatPending?.timer);
  formatPending = null;
  dropClock();
}
async function savePreferences() {
  if (!draft || !livePrefs() || settingsIssue() || busy || formatPending) return;
  const id = requestId();
  const value = "S" + id + draft.session + draft.base + draft.values;
  const fail = message => {
    if (formatPending?.id !== id) return;
    clearTimeout(formatPending.timer);
    formatPending = null;
    draft = null;
    dropClock();
    watchClock();
    notice(message,true);
  };
  formatPending = {id,session:draft.session,values:draft.values,
    timer:setTimeout(() => fail("No confirmation from the clock. Check its display."),12000)};
  renderPreferences();
  try { await request("clockRequest","set",{value},generation); }
  catch (error) { fail(error.message); }
}
document.addEventListener("visibilitychange",() => {
  if (document.hidden) dropClock();
  watchClock();
});
const lightOn = key => state.get(key)?.value === "ON";
function lightEditor(key, toggleId, sliderId, steps) {
  const current = state.get(key);
  $(toggleId).checked = lightOn(key);
  if (changingRange.has(sliderId)) return;
  const known = Number.isFinite(current?.brightness);
  const value = known ? Math.max(1,Math.round(current.brightness*steps/255)) : 1;
  $(sliderId).value = value;
  put($(sliderId+"-out"),known ? (steps === 8 ? `${value} / 8` : `${value}%`) : "—");
}
function renderLights() {
  lightEditor("tubes","tube-power","tube-step",8);
  lightEditor("led","led-power","led-level",100);
  const led = state.get("led");
  const rgb = led?.color;
  if (rgb && ["r","g","b"].every(c => Number.isFinite(rgb[c])) && Number.isFinite(led.brightness)) {
    // The colour well represents output RGB; the brightness slider scales the same hue.
    const hex = "#" + ["r","g","b"].map(c => Math.round(rgb[c]*led.brightness/255).toString(16).padStart(2,"0")).join("");
    $("colour").value = hex;
    put($("colour-label"),hex.toUpperCase());
  } else {
    $("colour").value = "#000000";
    put($("colour-label"),"—");
  }
  const levels = [];
  if (usbReady() && state.has("tubes")) levels.push(lightOn("tubes") ? "Tubes on" : "Tubes off");
  if (usbReady() && led) levels.push(lightOn("led") ? "LEDs on" : "LEDs off");
  put($("p-lighting"),levels.join(" · "));
}
function renderEditors() {
  for (const key of ["digits","hold","duration"]) {
    if (fieldEdits.has(key)) continue;
    const val = raw(key);
    const name = val == null ? "" : String(val);
    if ($(key).value !== name) $(key).value = name;
  }
}
function addDisplayStatus(values, [supply,blanking,throttle,previous]) {
  const states = {128:"Off",64:"Starting",32:"Striking",16:"On"};
  values.hvStatus = states[supply & 0xf0] ?? "—";
  values.timerActive = supply & 1 ? "Active" : "Inactive";
  values.blanking = hexByte(blanking);
  values.throttle = throttle <= 9 ? throttle : "—";
  // The top bit distinguishes a real level of zero from no history.
  values.previous = previous >= 128 && previous <= 137 ? previous & 127 : "—";
}

const fixed = (value, places, unit) => numbers[places].format(value) + unit;
const volts = mv => fixed(mv/1000,3,"V");
const counts = n => numbers[0].format(n) + " raw";
function addMeasurements(values,m) {
  const [hv,target,drive,current,gate] = m.hv;
  const [usb,max5,min5,cpu,ref] = m.rail;
  const [threshold,compensation] = m.als;
  const [trim,div,fdiv,osc] = m.rtc;
  const [extra,colon,displayPeriod,staticDim,cycleDim] = m.display;
  // Keep the voltage and its setpoint on the same scale through startup and
  // shutdown. Only use a decimal scale identifiable from the NIX6 setpoint.
  const scale = [1,10,100].find(k => target >= 100*k && target < 250*k);
  const highVoltage = n => scale ? fixed(n/scale,1,"V") : counts(n);
  // A calibration offset is a difference. Converting it never adds 32.
  const unit = clock?.unit;
  const calibration = m.cal.map(n => numbers[2].format(n * (unit === "F" ? 0.09 : 0.05)));
  const offset = ref & 0x8000 ? ref-65536 : ref;
  Object.assign(values,{
    hv:highVoltage(hv), target:highVoltage(target),
    drive:drive <= 100 ? fixed(drive,0,"%") : counts(drive),
    current:fixed(current/1000,3,"mA"), gate:volts(gate), usbV:volts(usb),
    max5:volts(max5), min5:volts(min5), cpu:volts(cpu), threshold:volts(threshold),
    compensation, reference:Math.abs(offset) < 1000 ? volts(offset) : counts(ref),
    // The fractional timer scale is not established for this firmware.
    loopTime:counts(m.loop[0]), loopMax:counts(m.loop[1]),
    cal:unit ? calibration.join("/") + " °" + unit : "—",
    warm:numbers[0].format(m.warm) + " min", buttons:hexByte(m.buttons),
    trim, div, fdiv, osc, extra, colon, displayPeriod,
    staticDim:staticDim <= 31 ? staticDim : "—", cycleDim:cycleDim <= 31 ? cycleDim : "—"
  });
}

function renderReadings() {
  const m = usbReady() ? latestSample : null;
  const mode = m ? (m.night ? "Night" : "Day") : "—";
  const temp = m ? temperature(m.temp / 1000,2) : "—";
  const ambient = m ? numbers[1].format(Math.min(100, m.mv / 24)) + " %" : "—";
  const power = !m || m.power < 0 ? "—" : m.power ? "On" : "Off";
  const values = {
    sensorVoltage: m ? numbers[3].format(m.mv / 1000) + "V (" + mode + ")" : "—",
    sensorTemp: m ? temperature(m.temp / 1000,3) : "—",
    ambient, mode, power,
    onTime: m ? numbers[0].format(m.onTime) : "—",
    tubeLevel: m && m.power === 1 ? (m.level ? m.level + " / 8" : "—") : power,
    actualRGB: m ? [m.r,m.g,m.b].join(",") : "—"
  };
  if (m?.extended) addMeasurements(values,m);
  if (m?.panel) addDisplayStatus(values,m.panel);
  fillGrid(liveFields, values);
  fillGrid(displayFields, values);
  for (const node of bindings.get("tubeLevel")) put(node,values.tubeLevel);
  put($("tile-temperature"),temp);
  put($("tile-ambient"),ambient);
  put($("tile-mode"),mode);
  paintIcon(document.querySelector('[data-icon="mode"]'), mode === "Day" ? "day" : "mode");
  put($("p-sensors"),m ? temp : "");
  $("high-speed").setAttribute("aria-pressed",String(viewMode === 2 && m?.period === 100));
}
function renderEnabled() {
  renderPreferences();
  const ready = usbReady() && !busy;
  renderAnti();
  renderNight();
  renderColours();
  renderWeekly();
  $("high-speed").disabled = !ready;
  for (const node of document.querySelectorAll("[data-cmd]")) {
    const key = node.dataset.cmd;
    let enabled;
    if (key === "restart") enabled = connected && !busy && state.has("restart");
    else if (key === "saveTimer") enabled = ready && state.has("duration");
    else if (key === "saveDisplay") enabled = ready && state.has("digits") && state.has("hold");
    else enabled = ready && state.has(key);
    node.disabled = !enabled;
  }
  $("override-form").querySelector("[type=submit]").disabled = !(ready && ["show","digits","hold"].every(k=>state.has(k)));
  $("timer-form").querySelector("[type=submit]").disabled = !(ready && ["start","duration"].every(k=>state.has(k)));
  for (const [id,key] of Object.entries({"tube-power":"tubes","tube-step":"tubes","led-power":"led","led-level":"led",colour:"led",digits:"digits",hold:"hold",duration:"duration"})) {
    $(id).disabled = !ready || !state.has(key);
  }
}
function redraw(key) {
  if (key === "zone" || key === "lastSync" || key === "ntpSample") { renderClock(); return; }
  const up = usbReady();
  if (!key || key === "usb") {
    tone($("usb-led"), up ? "USB connected" : raw("usb") === false ? "USB disconnected" : connected ? "Checking USB" : "USB unavailable", up ? "good" : raw("usb") === false ? "bad" : "");
    for (const [k,nodes] of bindings) nodes.forEach(n => put(n,displayState(k)));
    renderClock(); renderReadings(); renderDevice(); renderLights(); renderEditors();
  } else {
    bindings.get(key)?.forEach(n => put(n,displayState(key)));
    if (key === "tubes" || key === "led") renderLights();
    if (["duration","digits","hold"].includes(key)) renderEditors();
  }
  const hold = raw("hold");
  put($("p-override"), !usbReady() || !Number.isFinite(hold) ? "" : hold ? `Hold · ${hold} s` : "Hold until cleared");
  const timer = displayState("timerReply");
  put($("p-timer"), timer === "—" || timer === "No timer reply" ? "" : timer);
  const info = ["hardware","firmware"].map(displayState).filter(v => v !== "—");
  put($("p-network"),info.join(" · "));
  renderEnabled();
}
function receive(obj) {
  const key = byEntity.get(obj.id);
  if (!key) return;
  if (key === "details") {
    deviceInfo = raw("usb") === false ? null : parseDetails(obj.value);
    renderDevice();
    return;
  }
  if (key === "weeklyReply") { acceptWeekly(obj.value); return; }
  if (key === "coloursReply") { acceptColours(obj.value); return; }
  if (key === "nightReply") { acceptNight(obj.value); return; }
  if (key === "antiReply") { acceptAnti(obj.value); return; }
  if (key === "time") { receiveClock(obj.value); return; }
  const previous = state.get(key);
  state.set(key, {...previous, ...obj});
  if (key === "sample") {
    if (raw("usb") !== false) setSample(parseSample(obj.value));
    return;
  }
  if (key === "zone" && (!previous?.value || obj.value === "pending")) initialiseZone();
  if (key === "usb") {
    if (obj.value && !previous?.value) watchClock();
    if (!obj.value) clearClock();
    if (obj.value === false) { deviceInfo = null; setSample(null); resetAnti(); resetNight(); resetColours(); resetWeekly(); }
    else if (!previous?.value) { openAnti(); openNight(); openColours(); openWeekly(); }
    checkPanel();
    if (previous?.value === true && obj.value === false) {
      generation++;
      awaiting = null;
      notice("USB disconnected. Clock controls are paused.",true,"usb");
    } else if (obj.value && $("notice").dataset.source === "usb") {
      clearNotice();
    }
  }
  redraw(key);
  if (awaiting && Date.now() < awaiting.until) {
    if (awaiting.key === "sync" && key === "lastSync" && previous?.value !== obj.value && stamp(obj.value)) {
      notice("The clock verified the sync."); awaiting = null;
    } else if (awaiting.key !== "sync" && key === "receipt" && obj.value && !/^Waiting/.test(obj.value)) {
      notice(obj.value); awaiting = null;
    }
  }
}
function clearRemote() {
  setView(0);
  setSample(null);
  generation++;
  connected = false;
  awaiting = null;
  state.clear();
  deviceInfo = null;
  settingZone = false;
  clearClock();
  resetAnti();
  resetNight();
  resetColours();
  resetWeekly();
  changingRange.clear();
  redraw();
}
function connect() {
  if (stream) stream.close();
  clearRemote();
  tone($("bridge-led"),"Connecting","");
  stream = new EventSource("/events");
  stream.onopen = () => {
    clearRemote();
    connected = true;
    lastContact = Date.now();
    tone($("bridge-led"),"Bridge online","good");
    redraw();
  };
  stream.addEventListener("ping",() => { lastContact = Date.now(); });
  stream.addEventListener("state",event => {
    lastContact = Date.now();
    try { receive(JSON.parse(event.data)); }
    catch (error) { console.warn("Invalid bridge event",error); }
  });
  stream.onerror = () => {
    clearRemote();
    tone($("bridge-led"),"Reconnecting","bad");
  };
}
/* Device controls and measurement requests use the authenticated ESPHome API. */
function entityURL(key, action, params = {}) {
  const path = entities[key].split("/").map(encodeURIComponent).join("/");
  const query = Object.entries(params).map(([k,v]) => `${encodeURIComponent(k)}=${encodeURIComponent(v)}`).join("&");
  return "/" + path + (action ? "/" + action : "") + (query ? "?" + query : "");
}
async function request(key, action, params, session) {
  if (generation !== session || !connected || (key !== "restart" && key !== "zone" && !usbReady())) throw Error("Connection changed. Try again after the clock reconnects.");
  const abort = new AbortController();
  const timeout = setTimeout(() => abort.abort(),4500);
  try {
    const body = params instanceof URLSearchParams ? params : undefined;
    const reply = await fetch(entityURL(key,action,body ? {} : params), {
      method:action ? "POST" : "GET", body, cache:"no-store", credentials:"same-origin",
      keepalive:key === "view", signal:abort.signal
    });
    if (!reply.ok) throw Error(`Bridge returned HTTP ${reply.status} for ${entities[key].split("/")[1]}.`);
    if (action) return;
    return await reply.json();
  } finally { clearTimeout(timeout); }
}
const sleep = ms => new Promise(resolve=>setTimeout(resolve,ms));
async function applyFields(fields,session) {
  for (const [key,value] of Object.entries(fields)) {
    const matches = obj => obj != null && String(obj.value) === String(value);
    if (!matches(state.get(key))) {
      await request(key,"set",{value},session);
      // An HTTP 200 queues the change. The subsequent button must see the applied value.
      let confirmed = false;
      for (let i=0; i<10 && !confirmed; ++i) {
        await sleep(i < 2 ? 45 : 100);
        if (generation !== session) throw Error("Connection changed while saving the input.");
        confirmed = matches(state.get(key));
        if (!confirmed && (i === 2 || i === 6 || i === 9)) {
          const reply = await request(key,"",{},session);
          if (generation !== session) throw Error("Connection changed while saving the input.");
          if (reply.id === entities[key]) { receive(reply); confirmed = matches(reply); }
        }
      }
      if (!confirmed) throw Error("The bridge did not confirm the input. Try again.");
    }
    fieldEdits.delete(key);
  }
  renderEditors();
}
function displayInputs() {
  const digits = $("digits").value.trim(), holdText = $("hold").value.trim();
  if (!/^(?:\d{1,6}|\d{0,4}\.\d{1,2})$/.test(digits)) {
    $("digits").focus(); throw Error("Use up to six digits, or a value such as 1234.56.");
  }
  const hold = Number(holdText);
  if (!/^\d+$/.test(holdText) || hold === 1 || hold > 254) {
    $("hold").focus(); throw Error("Use 0 to hold, or 2–254 seconds.");
  }
  return {digits,hold};
}
function timerInput() {
  const duration = $("duration").value.trim();
  const fields = duration.split(":");
  const total = fields.reduce((s,v)=>s*60+Number(v),0);
  const valid = fields.length <= 3 && fields.every((v,i) => /^\d+$/.test(v) && (fields.length === 1 || v.length <= 2) && (!i || Number(v) < 60));
  if (!valid || !total || total > 359999) {
    $("duration").focus(); throw Error("Use a duration from 1 second to 99:59:59.");
  }
  return {duration};
}
async function perform(key, run) {
  if (busy || !connected || (key !== "restart" && key !== "zone" && !usbReady())) return;
  const session = generation;
  const focused = document.activeElement;
  busy = true;
  clearNotice();
  renderEnabled();
  try {
    await run(session);
    if (key === "restart") { notice("Restart requested. The bridge will reconnect."); return; }
    if (generation !== session) return;
    if (key === "saveDisplay" || key === "saveTimer") notice("Values saved on the bridge.");
    else if (awaiting?.key === key) notice(key === "sync" ? "Sync requested. Waiting for verification." : "Command sent. Waiting for the clock.");
  } catch (error) {
    awaiting = null;
    if (key === "led" || key === "tubes") renderLights();
    notice(error.name === "AbortError" ? "The bridge took too long to reply. Check the clock state before retrying." : error.message,true);
  } finally {
    busy = false;
    // HTTP confirms queueing. The matching light state may arrive later.
    // Repainting from the previous event here would undo a slider gesture.
    if (key === "led" || key === "tubes") renderEnabled();
    else redraw();
    if (generation === session && focused instanceof HTMLElement && !focused.disabled && document.activeElement === document.body) {
      focused.focus({preventScroll:true});
    }
  }
}
function sendAction(key, entity, action, params, session) {
  awaiting = {key, until:Date.now()+18000};
  return request(entity,action,params,session);
}
function trigger(key) {
  if (key === "restart" && !window.confirm("Restart the NixieSync bridge?")) return;
  let fields;
  try {
    if (key === "show" || key === "saveDisplay") fields = displayInputs();
    if (key === "start" || key === "saveTimer") fields = timerInput();
  } catch (error) { notice(error.message,true); return; }
  return perform(key,async session => {
    if (fields) await applyFields(fields,session);
    if (key !== "saveDisplay" && key !== "saveTimer") await sendAction(key,key,"press",{},session);
  });
}
for (const node of document.querySelectorAll("[data-cmd]")) node.addEventListener("click",() => trigger(node.dataset.cmd));
$("anti").addEventListener("toggle",openAnti);
for (const node of [$("anti-enabled"),...antiSelects]) node.addEventListener("change",() => {
  antiMessage = "";
  antiError = false;
  renderAnti();
});
$("anti-discard").addEventListener("click",() => { fillAnti(antiBase); renderAnti(); });
$("anti-apply").addEventListener("click",() => sendAnti("A"));
$("anti-run").addEventListener("click",() => sendAnti(antiStop ? "S" : "G"));
$("sensors").addEventListener("toggle",checkPanel);
document.addEventListener("visibilitychange",checkPanel);
$("high-speed").addEventListener("click",() => {
  if ($("sensors").open && !document.hidden && usbReady()) setView(viewMode === 2 ? 1 : 2);
});
$("override-form").addEventListener("submit",event=>{event.preventDefault(); trigger("show");});
$("timer-form").addEventListener("submit",event=>{event.preventDefault(); trigger("start");});
for (const key of ["digits","hold","duration"]) $(key).addEventListener("input",() => fieldEdits.add(key));
function setLight(key,on,params = {}) {
  return perform(key,session => sendAction(key,key,on ? "turn_on" : "turn_off",params,session));
}
$("tube-power").addEventListener("change",event => setLight("tubes",event.target.checked));
$("led-power").addEventListener("change",event => setLight("led",event.target.checked));
for (const [id,key,steps] of [["tube-step","tubes",8],["led-level","led",100]]) {
  const input = $(id);
  input.addEventListener("input",() => {
    changingRange.add(id);
    put($(id+"-out"),steps === 8 ? `${input.value} / 8` : `${input.value}%`);
  });
  input.addEventListener("change",() => {
    const brightness = Math.round(Number(input.value)*255/steps);
    changingRange.delete(id);
    setLight(key,true,{brightness});
  });
  input.addEventListener("pointercancel",() => { changingRange.delete(id); renderLights(); });
}
$("colour").addEventListener("change",e => {
  const [r,g,b] = e.target.value.slice(1).match(/../g).map(s=>parseInt(s,16));
  const peak = Math.max(r,g,b);
  if (!peak) return setLight("led",false);
  const scale = c => Math.round(c*255/peak);
  return setLight("led",true,{r:scale(r),g:scale(g),b:scale(b),brightness:peak});
});
connect();
setInterval(() => {
  if (connected && Date.now()-lastContact > 50000) connect();
},10000);
window.addEventListener("online",() => { if (!connected) connect(); });
window.addEventListener("pagehide",() => { stream.close(); clearRemote(); });
window.addEventListener("pageshow",event => { if (event.persisted) connect(); });
