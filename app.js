import { initializeApp } from "https://www.gstatic.com/firebasejs/10.12.2/firebase-app.js";

import {
  getDatabase,
  ref,
  onValue,
  set
} from "https://www.gstatic.com/firebasejs/10.12.2/firebase-database.js";

import {
  getAuth,
  signInAnonymously,
  onAuthStateChanged
} from "https://www.gstatic.com/firebasejs/10.12.2/firebase-auth.js";

const firebaseConfig = {
  apiKey: "AIzaSyD69UthfpO3blXr-bkYJ4f-vK9CiZDSsR8",
  authDomain: "venusjean-253b5.firebaseapp.com",
  databaseURL: "https://venusjean-253b5-default-rtdb.europe-west1.firebasedatabase.app",
  projectId: "venusjean-253b5",
  storageBucket: "venusjean-253b5.firebasestorage.app",
  messagingSenderId: "363163389168",
  appId: "1:363163389168:web:25db157498b3a917e5c635",
  measurementId: "G-6YSNGE4KBQ"
};

const firebaseApp = initializeApp(firebaseConfig);
const auth = getAuth(firebaseApp);
const db = getDatabase(firebaseApp);

const $ = (id) => document.getElementById(id);

let allSensorData = {};
let chart;
let currentTemperature = null;
let currentHumidity = null;

function setConnection(connected, message) {
  $("connectionDot").classList.toggle("connected", connected);
  $("connectionText").textContent = message;
}

function toBoolean(value) {
  return value === true || value === 1 || value === "1" || value === "true";
}

function updateClock() {
  const now = new Date();

  $("currentDate").textContent = now.toLocaleDateString("en-PH", {
    year: "numeric",
    month: "long",
    day: "numeric"
  });

  $("currentTime").textContent = now.toLocaleTimeString("en-PH");
}

setInterval(updateClock, 1000);
updateClock();

function initializeChart() {
  const ctx = $("sensorChart");

  chart = new Chart(ctx, {
    type: "line",
    data: {
      labels: [],
      datasets: [
        {
          label: "Temperature (°C)",
          data: [],
          borderColor: "#5ee7ff",
          backgroundColor: "rgba(94,231,255,.10)",
          borderWidth: 2,
          tension: 0.35,
          yAxisID: "temperatureAxis"
        },
        {
          label: "Humidity (%)",
          data: [],
          borderColor: "#7774ff",
          backgroundColor: "rgba(119,116,255,.10)",
          borderWidth: 2,
          tension: 0.35,
          yAxisID: "humidityAxis"
        }
      ]
    },
    options: {
      responsive: true,
      maintainAspectRatio: false,
      interaction: {
        mode: "index",
        intersect: false
      },
      plugins: {
        legend: {
          labels: {
            color: "#f5f7ff"
          }
        }
      },
      scales: {
        x: {
          ticks: { color: "#8f98b3" },
          grid: { color: "rgba(255,255,255,.05)" }
        },
        temperatureAxis: {
          type: "linear",
          position: "left",
          ticks: { color: "#5ee7ff" },
          grid: { color: "rgba(255,255,255,.05)" }
        },
        humidityAxis: {
          type: "linear",
          position: "right",
          min: 0,
          max: 100,
          ticks: { color: "#7774ff" },
          grid: { drawOnChartArea: false }
        }
      }
    }
  });
}

function getSortedRecords() {
  const records = [];

  Object.entries(allSensorData || {}).forEach(([date, dayData]) => {
    if (!dayData || typeof dayData !== "object") return;

    Object.entries(dayData).forEach(([time, values]) => {
      if (!values || typeof values !== "object") return;

      const temperature = Number(values.temperature);
      const humidity = Number(values.humidity);

      if (!Number.isFinite(temperature) || !Number.isFinite(humidity)) return;

      records.push({
        date,
        time,
        temperature,
        humidity
      });
    });
  });

  records.sort((a, b) => {
    return `${a.date}/${a.time}`.localeCompare(`${b.date}/${b.time}`);
  });

  return records;
}

function updateChart() {
  const records = getSortedRecords().slice(-20);

  chart.data.labels = records.map(record => record.time.replaceAll("-", ":"));
  chart.data.datasets[0].data = records.map(record => record.temperature);
  chart.data.datasets[1].data = records.map(record => record.humidity);

  chart.update();
}

function updateSensorCards(data) {
  if (!data || typeof data !== "object") return;

  const temperature = Number(data.temperature);
  const humidity = Number(data.humidity);

  if (Number.isFinite(temperature)) {
    currentTemperature = temperature;
    $("temperatureValue").textContent = temperature.toFixed(1);
    $("temperatureStatus").textContent = "Latest sensor reading";
  }

  if (Number.isFinite(humidity)) {
    currentHumidity = humidity;
    $("humidityValue").textContent = humidity.toFixed(1);
    $("humidityStatus").textContent = "Latest sensor reading";
  }
}

function updateMotion(detected) {
  const card = $("motionCard");

  card.classList.toggle("motion-detected", detected);

  if (detected) {
    $("motionValue").textContent = "MOTION DETECTED";
    $("motionDescription").textContent = "Movement detected! Both LEDs should turn ON.";
    $("motionSymbol").textContent = "⚠";
  } else {
    $("motionValue").textContent = "NO MOTION";
    $("motionDescription").textContent = "The area is currently clear.";
    $("motionSymbol").textContent = "◉";
  }
}

function updateLed(number, isOn) {
  const status = $(`led${number}Status`);
  const bulb = $(`led${number}Bulb`);
  const card = bulb.closest(".led-card");

  status.textContent = isOn ? "ON" : "OFF";
  card.classList.toggle("is-on", isOn);
}

function renderHistory() {
  const selectedDate = $("historyDate").value;
  const records = getSortedRecords().filter(record => record.date === selectedDate);

  $("recordCount").textContent = `${records.length} record(s)`;

  const tbody = $("historyTableBody");
  tbody.innerHTML = "";

  if (records.length === 0) {
    tbody.innerHTML = `<tr><td colspan="3">No records available for this date.</td></tr>`;
    return;
  }

  records.reverse().forEach(record => {
    const row = document.createElement("tr");

    const timeCell = document.createElement("td");
    const tempCell = document.createElement("td");
    const humidityCell = document.createElement("td");

    timeCell.textContent = record.time.replaceAll("-", ":");
    tempCell.textContent = `${record.temperature.toFixed(1)} °C`;
    humidityCell.textContent = `${record.humidity.toFixed(1)} %`;

    row.append(timeCell, tempCell, humidityCell);
    tbody.appendChild(row);
  });
}

function setDefaultHistoryDate() {
  const now = new Date();
  const localDate = new Date(now.getTime() - now.getTimezoneOffset() * 60000)
    .toISOString()
    .slice(0, 10);

  $("historyDate").value = localDate;
}

function listenToFirebase() {
  onValue(ref(db, ".info/connected"), snapshot => {
    setConnection(snapshot.val() === true, snapshot.val() ? "Firebase Connected" : "Disconnected");
  });

  onValue(ref(db, "ESP32_Data"), snapshot => {
    allSensorData = snapshot.val() || {};

    const records = getSortedRecords();

    if (records.length > 0) {
      const latest = records[records.length - 1];
      updateSensorCards(latest);
    }

    updateChart();
    renderHistory();
  });

  onValue(ref(db, "Motion_Status/detected"), snapshot => {
    updateMotion(toBoolean(snapshot.val()));
  });

  onValue(ref(db, "LED_Status/LED1"), snapshot => {
    updateLed(1, toBoolean(snapshot.val()));
  });

  onValue(ref(db, "LED_Status/LED2"), snapshot => {
    updateLed(2, toBoolean(snapshot.val()));
  });
}

async function controlLed(number, state) {
  try {
    await set(ref(db, `LED_Control/LED${number}`), state);
  } catch (error) {
    console.error("LED control error:", error);
    alert("Unable to send LED command. Check your Firebase connection.");
  }
}

$("led1On").addEventListener("click", () => controlLed(1, true));
$("led1Off").addEventListener("click", () => controlLed(1, false));
$("led2On").addEventListener("click", () => controlLed(2, true));
$("led2Off").addEventListener("click", () => controlLed(2, false));

$("toggleHistory").addEventListener("click", () => {
  const panel = $("historyContent");
  panel.classList.toggle("hidden");

  $("toggleHistory").textContent =
    panel.classList.contains("hidden") ? "SHOW HISTORY" : "HIDE HISTORY";

  if (!panel.classList.contains("hidden")) {
    renderHistory();
  }
});

$("historyDate").addEventListener("change", renderHistory);

initializeChart();
setDefaultHistoryDate();

onAuthStateChanged(auth, user => {
  if (user) {
    listenToFirebase();
  }
});

signInAnonymously(auth).catch(error => {
  console.error("Firebase authentication error:", error);
  setConnection(false, "Authentication failed");
});