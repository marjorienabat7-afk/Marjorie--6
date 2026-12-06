
import {
    initializeApp
  } from "https://www.gstatic.com/firebasejs/10.12.2/firebase-app.js";
  
  import {
    getDatabase,
    ref,
    onValue,
    set
  } from "https://www.gstatic.com/firebasejs/10.12.2/firebase-database.js";
  
  import {
    getAuth,
    signInAnonymously
  } from "https://www.gstatic.com/firebasejs/10.12.2/firebase-auth.js";
  
  // =====================================================
  // MARJORIE FIREBASE WEB CONFIGURATION
  // =====================================================
  
  const firebaseConfig = {
    apiKey: "AIzaSyCN5MFTQ5fsVjnLY79kNe3YkDRPrbIoH5Y",
    authDomain: "marjoriee-f48ef.firebaseapp.com",
    databaseURL: "https://marjoriee-f48ef-default-rtdb.firebaseio.com",
    projectId: "marjoriee-f48ef",
    storageBucket: "marjoriee-f48ef.firebasestorage.app",
    messagingSenderId: "828309284499",
    appId: "1:828309284499:web:79a65eae1c6c784f4ecf66"
  };
  
  // =====================================================
  // INITIALIZE FIREBASE
  // =====================================================
  
  const app = initializeApp(firebaseConfig);
  const auth = getAuth(app);
  const db = getDatabase(app);
  
  let allSensorData = {};
  let selectedDate = "";
  let sensorChart = null;
  let authenticated = false;
  
  const $ = id => document.getElementById(id);
  
  const statusElement = $("firebaseStatus");
  const currentTemperature = $("currentTemperature");
  const currentHumidity = $("currentHumidity");
  
  const graphDate = $("graphDate");
  const historyDate = $("historyDate");
  
  const historyBody = $("historyTableBody");
  const recordCount = $("recordCount");
  
  const toggleHistory = $("toggleHistory");
  const historyContent = $("historyContent");
  
  // =====================================================
  // FIREBASE STATUS
  // =====================================================
  
  function setStatus(message, connected) {
  
    statusElement.textContent =
      "Firebase Status: " + message;
  
    statusElement.classList.toggle(
      "status-connected",
      connected
    );
  
    statusElement.classList.toggle(
      "status-error",
      !connected
    );
  }
  
  // =====================================================
  // DATA HELPERS
  // =====================================================
  
  function toNumber(value) {
  
    const n = Number(value);
  
    return Number.isFinite(n) ? n : null;
  }
  
  function formatNumber(value) {
  
    return value === null || value === undefined
      ? "--"
      : Number(value).toFixed(1);
  }
  
  function getLatestReading(data) {
  
    let latest = null;
  
    for (const date of Object.keys(data || {}).sort()) {
  
      for (const time of Object.keys(data[date] || {}).sort()) {
  
        const r = data[date][time];
  
        if (!r || typeof r !== "object") continue;
  
        const temperature = toNumber(r.temperature);
        const humidity = toNumber(r.humidity);
  
        if (
          temperature === null &&
          humidity === null
        ) continue;
  
        latest = {
          date,
          time,
          temperature,
          humidity
        };
      }
    }
  
    return latest;
  }
  
  function getDateList(data) {
  
    return Object.keys(data || {})
      .filter(k => data[k] && typeof data[k] === "object")
      .sort()
      .reverse();
  }
  
  // =====================================================
  // DATE SELECTORS
  // =====================================================
  
  function populateDateSelect() {
  
    const dates = getDateList(allSensorData);
  
    for (const select of [graphDate, historyDate]) {
  
      select.innerHTML = "";
  
      if (!dates.length) {
  
        const option = document.createElement("option");
  
        option.value = "";
        option.textContent = "No dates available";
  
        select.appendChild(option);
  
      } else {
  
        dates.forEach(date => {
  
          const option = document.createElement("option");
  
          option.value = date;
          option.textContent = date;
  
          select.appendChild(option);
        });
  
        select.value = dates.includes(selectedDate)
          ? selectedDate
          : dates[0];
      }
    }
  }
  
  // =====================================================
  // READINGS FOR SELECTED DATE
  // =====================================================
  
  function getReadingsForDate(date) {
  
    const dayData = allSensorData[date];
  
    if (!dayData || typeof dayData !== "object") {
      return [];
    }
  
    return Object.keys(dayData)
      .sort()
      .filter(t => dayData[t] && typeof dayData[t] === "object")
      .map(time => ({
  
        time,
  
        temperature: toNumber(
          dayData[time].temperature
        ),
  
        humidity: toNumber(
          dayData[time].humidity
        )
  
      }))
      .filter(r =>
        r.temperature !== null ||
        r.humidity !== null
      );
  }
  
  // =====================================================
  // CURRENT SENSOR READING
  // =====================================================
  
  function updateCurrentReading() {
  
    const latest = getLatestReading(allSensorData);
  
    currentTemperature.textContent =
      latest
        ? formatNumber(latest.temperature) + " °C"
        : "-- °C";
  
    currentHumidity.textContent =
      latest
        ? formatNumber(latest.humidity) + " %"
        : "-- %";
  
    if (latest) {
      console.log("[MARJORIE] LATEST READING:", latest);
    }
  }
  
  // =====================================================
  // SENSOR GRAPH
  // =====================================================
  
  function updateChart() {
  
    if (typeof Chart === "undefined") {
  
      console.error("[MARJORIE GRAPH] Chart.js is not loaded.");
  
      return;
    }
  
    const date = graphDate.value || selectedDate;
  
    const readings = getReadingsForDate(date);
  
    const canvas = $("sensorChart");
  
    if (sensorChart) {
      sensorChart.destroy();
    }
  
    sensorChart = new Chart(canvas, {
  
      type: "line",
  
      data: {
  
        labels: readings.map(r => r.time),
  
        datasets: [
  
          {
            label: "Temperature (°C)",
            data: readings.map(r => r.temperature),
            yAxisID: "temperature",
            tension: .3,
            borderWidth: 3,
            borderColor: "#9333ea",
            backgroundColor: "rgba(147,51,234,.15)",
            pointBackgroundColor: "#7e22ce",
            pointBorderColor: "#fff",
            pointRadius: 4
          },
  
          {
            label: "Humidity (%)",
            data: readings.map(r => r.humidity),
            yAxisID: "humidity",
            tension: .3,
            borderWidth: 3,
            borderColor: "#ec4899",
            backgroundColor: "rgba(236,72,153,.15)",
            pointBackgroundColor: "#db2777",
            pointBorderColor: "#fff",
            pointRadius: 4
          }
  
        ]
      },
  
      options: {
  
        responsive: true,
        maintainAspectRatio: false,
  
        animation: {
          duration: 300
        },
  
        interaction: {
          mode: "index",
          intersect: false
        },
  
        scales: {
  
          temperature: {
  
            type: "linear",
            position: "left",
  
            title: {
              display: true,
              text: "Temperature (°C)",
              color: "#7e22ce"
            },
  
            ticks: {
              color: "#581c87"
            }
          },
  
          humidity: {
  
            type: "linear",
            position: "right",
  
            title: {
              display: true,
              text: "Humidity (%)",
              color: "#a21caf"
            },
  
            ticks: {
              color: "#831843"
            },
  
            grid: {
              drawOnChartArea: false
            }
          }
        },
  
        plugins: {
  
          legend: {
            labels: {
              color: "#581c87"
            }
          }
        }
      }
    });
  
    console.log(
      "[MARJORIE GRAPH] UPDATED:",
      date,
      readings.length,
      "records"
    );
  }
  
  // =====================================================
  // SENSOR HISTORY TABLE
  // =====================================================
  
  function updateHistory() {
  
    const date = historyDate.value || selectedDate;
  
    const readings = getReadingsForDate(date);
  
    historyBody.innerHTML = "";
  
    if (!readings.length) {
  
      const row = document.createElement("tr");
  
      const cell = document.createElement("td");
  
      cell.colSpan = 3;
      cell.textContent = "No sensor data available.";
  
      row.appendChild(cell);
  
      historyBody.appendChild(row);
  
    } else {
  
      readings.slice().reverse().forEach(r => {
  
        const row = document.createElement("tr");
  
        const values = [
  
          r.time,
  
          formatNumber(r.temperature) + " °C",
  
          formatNumber(r.humidity) + " %"
  
        ];
  
        values.forEach(value => {
  
          const cell = document.createElement("td");
  
          cell.textContent = value;
  
          row.appendChild(cell);
        });
  
        historyBody.appendChild(row);
      });
    }
  
    recordCount.textContent =
      readings.length +
      (readings.length === 1 ? " record" : " records");
  
    console.log(
      "[MARJORIE HISTORY] UPDATED:",
      date,
      readings.length,
      "records"
    );
  }
  
  // =====================================================
  // UPDATE DASHBOARD
  // =====================================================
  
  function updateDashboard() {
  
    const dates = getDateList(allSensorData);
  
    console.log("[MARJORIE] AVAILABLE DATES:", dates);
  
    if (!dates.length) {
  
      selectedDate = "";
  
      currentTemperature.textContent = "-- °C";
      currentHumidity.textContent = "-- %";
  
      populateDateSelect();
  
      updateChart();
      updateHistory();
  
      return;
    }
  
    if (!dates.includes(selectedDate)) {
      selectedDate = dates[0];
    }
  
    populateDateSelect();
  
    updateCurrentReading();
  
    updateChart();
  
    updateHistory();
  }
  
  // =====================================================
  // RELAY DISPLAY
  // =====================================================
  
  function renderRelay(number, value) {
  
    const button = $("relay" + number + "Button");
  
    const label = $("relay" + number + "Status");
  
    const isOn = value === true;
  
    label.textContent = isOn
      ? "Status: ON"
      : "Status: OFF";
  
    button.textContent = isOn
      ? "TURN OFF"
      : "TURN ON";
  
    button.classList.toggle("on", isOn);
  
    button.disabled = !authenticated;
  
    button.dataset.state = String(isOn);
  }
  
  // =====================================================
  // RELAY CONTROL
  // =====================================================
  
  async function toggleRelay(number) {
  
    if (!authenticated) return;
  
    const button = $("relay" + number + "Button");
  
    const current = button.dataset.state === "true";
  
    try {
  
      await set(
        ref(db, "Relay_Control/LED" + number),
        !current
      );
  
      console.log(
        "[MARJORIE RELAY " + number + "] Command:",
        !current ? "ON" : "OFF"
      );
  
    } catch (error) {
  
      console.error(
        "[MARJORIE RELAY " + number + "] WRITE ERROR:",
        error
      );
  
      alert(
        "Hindi naipadala ang relay command. Tingnan ang Firebase Rules at internet connection."
      );
    }
  }
  
  $("relay1Button").addEventListener("click", () => {
    toggleRelay(1);
  });
  
  $("relay2Button").addEventListener("click", () => {
    toggleRelay(2);
  });
  
  // =====================================================
  // GRAPH DATE EVENT
  // =====================================================
  
  graphDate.addEventListener("change", () => {
  
    selectedDate = graphDate.value;
  
    historyDate.value = selectedDate;
  
    updateChart();
  
    updateHistory();
  });
  
  // =====================================================
  // HISTORY DATE EVENT
  // =====================================================
  
  historyDate.addEventListener("change", () => {
  
    selectedDate = historyDate.value;
  
    graphDate.value = selectedDate;
  
    updateHistory();
  
    updateChart();
  });
  
  // =====================================================
  // SHOW / HIDE HISTORY
  // =====================================================
  
  toggleHistory.addEventListener("click", () => {
  
    const hidden =
      historyContent.classList.toggle("hidden");
  
    toggleHistory.textContent = hidden
      ? "Show History"
      : "Hide History";
  
    if (!hidden) {
      updateHistory();
    }
  });
  
  // =====================================================
  // MARJORIE CONSOLE
  // =====================================================
  
  console.log("=================================");
  console.log("MARJORIE NABAT FIREBASE DASHBOARD");
  console.log("Database path: /ESP32_Data");
  console.log("Relay path: /Relay_Control");
  console.log("=================================");
  
  setStatus("Authenticating...", false);
  
  // =====================================================
  // FIREBASE AUTHENTICATION
  // =====================================================
  
  signInAnonymously(auth)
  
  .then(() => {
  
    authenticated = true;
  
    console.log(
      "[MARJORIE FIREBASE AUTH] Anonymous dashboard login successful."
    );
  
    $("relay1Button").disabled = false;
  
    $("relay2Button").disabled = false;
  
    // SENSOR DATA LISTENER
    onValue(
      ref(db, "ESP32_Data"),
  
      snapshot => {
  
        console.log("[MARJORIE FIREBASE] Sensor data received.");
  
        const value = snapshot.val();
  
        allSensorData = value || {};
  
        setStatus("Connected", true);
  
        updateDashboard();
      },
  
      error => {
  
        console.error(
          "[MARJORIE FIREBASE] READ ERROR:",
          error
        );
  
        setStatus("Error", false);
      }
    );
  
    // RELAY 1 STATUS LISTENER
    onValue(
      ref(db, "Relay_Status/LED1"),
  
      snap => {
        renderRelay(1, snap.val() === true);
      },
  
      error => {
        console.error("[MARJORIE RELAY 1 STATUS ERROR]", error);
      }
    );
  
    // RELAY 2 STATUS LISTENER
    onValue(
      ref(db, "Relay_Status/LED2"),
  
      snap => {
        renderRelay(2, snap.val() === true);
      },
  
      error => {
        console.error("[MARJORIE RELAY 2 STATUS ERROR]", error);
      }
    );
  
  })
  
  .catch(error => {
  
    console.error(
      "[MARJORIE FIREBASE AUTH] Error:",
      error
    );
  
    setStatus("Authentication error", false);
  });