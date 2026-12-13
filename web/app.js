/* Dashboard logic.
   The scheduling maths lives in C++ (web/wasm/scheduler.js + .wasm). This file
   only collects input, calls Module.runSchedule() and draws the reply. */
(function () {
  "use strict";

  var PALETTE = [
    "#38bdf8", "#a78bfa", "#f472b6", "#34d399", "#fbbf24",
    "#f87171", "#22d3ee", "#c084fc", "#4ade80", "#fb923c",
  ];
  var IDLE_COLOR = "#334155";

  var state = {
    processes: [], // { pid, arrival, burst, priority }
    module: null,
    ready: false,
    colorByPid: {},
    results: null,
  };

  /* ---------- helpers ---------- */

  function $(id) {
    return document.getElementById(id);
  }

  function fmt(value) {
    if (value === null || value === undefined || Number.isNaN(value)) return "–";
    var rounded = Math.round(value * 100) / 100;
    return String(rounded);
  }

  function colorFor(pid) {
    if (pid === -1) return IDLE_COLOR;
    if (!state.colorByPid[pid]) {
      var keys = Object.keys(state.colorByPid).length;
      state.colorByPid[pid] = PALETTE[keys % PALETTE.length];
    }
    return state.colorByPid[pid];
  }

  function algorithmLabel(name) {
    switch (name) {
      case "fcfs": return "FCFS";
      case "sjf": return "SJF (non-preemptive)";
      case "rr": return "Round Robin";
      case "priority": return "Priority (non-preemptive)";
      default: return name;
    }
  }

  function showError(element, message) {
    element.textContent = message || "";
    element.style.display = message ? "block" : "none";
  }

  /* ---------- engine ---------- */

  function startEngine() {
    if (typeof createSchedulerModule !== "function") {
      setEngineState(false, "Engine file missing — run the wasm build");
      return;
    }
    createSchedulerModule({ locateFile: function (path) { return "wasm/" + path; } })
      .then(function (module) {
        state.module = module;
        state.ready = true;
        setEngineState(true, "C++ engine ready");
      })
      .catch(function (error) {
        setEngineState(false, "Engine failed to load");
        showError($("runError"), "The WebAssembly engine could not start: " + error);
      });
  }

  function setEngineState(ok, text) {
    $("engineDot").className = "dot " + (ok ? "dot-ok" : "dot-bad");
    $("engineText").textContent = text;
  }

  // Sends one request to the C++ engine and returns the parsed reply.
  function callEngine(request) {
    var reply = state.module.runSchedule(JSON.stringify(request));
    return JSON.parse(reply);
  }

  /* ---------- process table ---------- */

  function renderProcesses() {
    var body = $("processBody");
    body.innerHTML = "";

    state.processes.forEach(function (process, index) {
      var row = document.createElement("tr");

      function addCell(value, step, onChange) {
        var cell = document.createElement("td");
        var input = document.createElement("input");
        input.type = "number";
        input.step = step;
        input.value = value;
        input.className = "cell-input";
        input.addEventListener("change", function () {
          onChange(input);
        });
        cell.appendChild(input);
        row.appendChild(cell);
        return input;
      }

      addCell(process.pid, "1", function (input) {
        var value = Math.round(Number(input.value));
        if (!Number.isFinite(value) || value < 1) {
          input.classList.add("invalid");
          return;
        }
        if (state.processes.some(function (other, i) { return i !== index && other.pid === value; })) {
          input.classList.add("invalid");
          showError($("formError"), "Process id " + value + " is already used.");
          return;
        }
        input.classList.remove("invalid");
        showError($("formError"), "");
        state.processes[index].pid = value;
        renderProcesses();
      });

      addCell(process.arrival, "any", function (input) {
        var value = Number(input.value);
        if (!Number.isFinite(value) || value < 0) {
          input.classList.add("invalid");
          return;
        }
        input.classList.remove("invalid");
        state.processes[index].arrival = value;
      });

      addCell(process.burst, "any", function (input) {
        var value = Number(input.value);
        if (!Number.isFinite(value) || value <= 0) {
          input.classList.add("invalid");
          return;
        }
        input.classList.remove("invalid");
        state.processes[index].burst = value;
      });

      addCell(process.priority, "1", function (input) {
        var value = Math.round(Number(input.value));
        if (!Number.isFinite(value) || value < 0) {
          input.classList.add("invalid");
          return;
        }
        input.classList.remove("invalid");
        state.processes[index].priority = value;
      });

      var actions = document.createElement("td");
      var remove = document.createElement("button");
      remove.type = "button";
      remove.className = "btn btn-icon";
      remove.title = "Remove process";
      remove.textContent = "×";
      remove.addEventListener("click", function () {
        state.processes.splice(index, 1);
        renderProcesses();
      });
      actions.appendChild(remove);
      row.appendChild(actions);

      body.appendChild(row);
    });

    $("processEmpty").style.display = state.processes.length === 0 ? "block" : "none";
    $("processTable").style.display = state.processes.length === 0 ? "none" : "table";
    $("processCount").textContent =
      state.processes.length + (state.processes.length === 1 ? " process" : " processes");

    // Suggest the next free pid in the form.
    var candidate = 1;
    var used = state.processes.map(function (process) { return process.pid; });
    while (used.indexOf(candidate) !== -1) candidate += 1;
    $("pidInput").value = candidate;
  }

  function addProcessFromForm(event) {
    event.preventDefault();
    var error = $("formError");
    var pid = Math.round(Number($("pidInput").value));
    var arrival = Number($("arrivalInput").value);
    var burst = Number($("burstInput").value);
    var priority = Math.round(Number($("priorityInput").value));

    if (!Number.isFinite(pid) || pid < 1) {
      showError(error, "Process id must be a whole number of 1 or more.");
      return;
    }
    if (state.processes.some(function (process) { return process.pid === pid; })) {
      showError(error, "Process id " + pid + " is already used.");
      return;
    }
    if (!Number.isFinite(arrival) || arrival < 0) {
      showError(error, "Arrival time must be zero or more.");
      return;
    }
    if (!Number.isFinite(burst) || burst <= 0) {
      showError(error, "Burst time must be greater than zero.");
      return;
    }
    if (!Number.isFinite(priority) || priority < 0) {
      showError(error, "Priority must be a whole number of 0 or more.");
      return;
    }

    showError(error, "");
    state.processes.push({ pid: pid, arrival: arrival, burst: burst, priority: priority });
    renderProcesses();
  }

  /* ---------- samples ---------- */

  function renderSampleChips() {
    var wrap = $("sampleChips");
    wrap.innerHTML = "";
    (window.SAMPLE_DATASETS || []).forEach(function (dataset) {
      var chip = document.createElement("button");
      chip.type = "button";
      chip.className = "chip";
      chip.textContent = dataset.name;
      chip.title = dataset.description;
      chip.addEventListener("click", function () {
        loadSample(dataset.id);
      });
      wrap.appendChild(chip);
    });
  }

  function loadSample(id) {
    var dataset = (window.SAMPLE_DATASETS || []).find(function (item) {
      return item.id === id;
    });
    if (!dataset) return;
    state.colorByPid = {};
    state.processes = dataset.processes.map(function (row) {
      return { pid: row[0], arrival: row[1], burst: row[2], priority: row[3] };
    });
    renderProcesses();
    showError($("formError"), "");
    showError($("runError"), "");
  }

  /* ---------- running ---------- */

  function runSchedule() {
    var error = $("runError");
    if (!state.ready) {
      showError(error, "The engine is not ready yet. Wait a moment and try again.");
      return;
    }
    var algorithm = $("algorithmSelect").value;
    var quantum = Number($("quantumInput").value);
    if ((algorithm === "rr" || algorithm === "all") && (!Number.isFinite(quantum) || quantum <= 0)) {
      showError(error, "Time quantum must be greater than zero.");
      return;
    }

    var request = {
      algorithm: algorithm,
      quantum: quantum,
      processes: state.processes.map(function (process) {
        return {
          pid: process.pid,
          arrival: process.arrival,
          burst: process.burst,
          priority: process.priority,
        };
      }),
    };

    var reply;
    try {
      reply = callEngine(request);
    } catch (problem) {
      showError(error, "The engine returned an unexpected reply: " + problem);
      return;
    }

    if (!reply.ok) {
      showError(error, reply.error || "The schedule could not be computed.");
      return;
    }
    showError(error, "");

    if (algorithm === "all") {
      state.results = reply.results;
      renderResult(reply.results[0]);
      renderComparison(reply.results);
      renderComparisonEmpty(false);
    } else {
      state.results = [reply];
      renderResult(reply);
      renderComparison(null);
      renderComparisonEmpty(true);
    }
  }

  function renderComparisonEmpty(empty) {
    $("comparisonEmpty").style.display = empty ? "block" : "none";
    $("comparisonTable").style.display = empty ? "none" : "table";
    if (empty) {
      $("comparisonBody").innerHTML = "";
      $("waitingBars").innerHTML = "";
    }
  }

  /* ---------- results ---------- */

  function renderResult(result) {
    $("resultsTitle").textContent = algorithmLabel(result.algorithm) + " results";
    $("resultsHint").textContent =
      "Makespan " + fmt(result.makespan) + " · idle " + fmt(result.idleTime) +
      " · CPU use " + fmt(result.cpuUtilization) + "%";

    renderGantt(result);
    renderAverages(result);
    renderStats(result);
  }

  function renderGantt(result) {
    var host = $("gantt");
    host.innerHTML = "";

    var timeline = result.timeline || [];
    if (timeline.length === 0) {
      host.innerHTML = '<p class="empty-state">No timeline to draw.</p>';
      return;
    }
    var makespan = result.makespan > 0 ? result.makespan : 1;

    var track = document.createElement("div");
    track.className = "gantt-track";
    timeline.forEach(function (segment) {
      var block = document.createElement("div");
      var width = ((segment.end - segment.start) / makespan) * 100;
      block.className = "gantt-block" + (segment.pid === -1 ? " gantt-idle" : "");
      block.style.width = width + "%";
      block.style.background = segment.pid === -1 ? "" : colorFor(segment.pid);
      block.title =
        (segment.pid === -1 ? "Idle" : "P" + segment.pid) +
        " from " + fmt(segment.start) + " to " + fmt(segment.end) +
        " (" + fmt(segment.end - segment.start) + " time units)";
      if (width > 4) {
        block.innerHTML =
          '<span class="gantt-label">' +
          (segment.pid === -1 ? "idle" : "P" + segment.pid) +
          "</span>";
      }
      track.appendChild(block);
    });
    host.appendChild(track);

    // Time axis: label segment boundaries, skip some when they are crowded.
    var boundaries = [];
    timeline.forEach(function (segment, index) {
      if (index === 0) boundaries.push(segment.start);
      boundaries.push(segment.end);
    });
    var step = Math.ceil(boundaries.length / 12);

    var axis = document.createElement("div");
    axis.className = "gantt-axis";
    boundaries.forEach(function (time, index) {
      if (index % step !== 0 && index !== boundaries.length - 1) return;
      var tick = document.createElement("span");
      tick.className = "gantt-tick";
      tick.style.left = (time / makespan) * 100 + "%";
      tick.textContent = fmt(time);
      axis.appendChild(tick);
    });
    host.appendChild(axis);
  }

  function renderAverages(result) {
    var host = $("averages");
    host.innerHTML = "";
    var items = [
      ["Average waiting", result.averages.waiting, ""],
      ["Average turnaround", result.averages.turnaround, ""],
      ["Average response", result.averages.response, ""],
      ["CPU utilization", result.cpuUtilization, "%"],
    ];
    items.forEach(function (item) {
      var card = document.createElement("div");
      card.className = "avg-card";
      card.innerHTML =
        '<span class="avg-value">' + fmt(item[1]) + item[2] + "</span>" +
        '<span class="avg-label">' + item[0] + "</span>";
      host.appendChild(card);
    });
  }

  function renderStats(result) {
    var body = $("statsBody");
    body.innerHTML = "";
    (result.processes || []).forEach(function (stat) {
      var row = document.createElement("tr");
      var cells = [
        { text: "P" + stat.pid, color: colorFor(stat.pid) },
        { text: fmt(stat.arrival) },
        { text: fmt(stat.burst) },
        { text: fmt(stat.start) },
        { text: fmt(stat.completion) },
        { text: fmt(stat.turnaround) },
        { text: fmt(stat.waiting) },
        { text: fmt(stat.response) },
      ];
      cells.forEach(function (cell, index) {
        var td = document.createElement("td");
        td.textContent = cell.text;
        if (index === 0) {
          td.className = "pid-cell";
          td.style.setProperty("--pid-color", cell.color);
        }
        row.appendChild(td);
      });
      body.appendChild(row);
    });
  }

  function renderComparison(results) {
    if (!results) return;
    var body = $("comparisonBody");
    body.innerHTML = "";
    var maxWaiting = 0;
    results.forEach(function (result) {
      maxWaiting = Math.max(maxWaiting, result.averages.waiting);
    });

    results.forEach(function (result) {
      var row = document.createElement("tr");
      var cells = [
        algorithmLabel(result.algorithm),
        fmt(result.averages.waiting),
        fmt(result.averages.turnaround),
        fmt(result.averages.response),
        fmt(result.cpuUtilization) + "%",
      ];
      cells.forEach(function (text) {
        var td = document.createElement("td");
        td.textContent = text;
        row.appendChild(td);
      });
      body.appendChild(row);
    });

    var bars = $("waitingBars");
    bars.innerHTML = "";
    results.forEach(function (result) {
      var row = document.createElement("div");
      row.className = "bar-row";
      var share = maxWaiting > 0 ? (result.averages.waiting / maxWaiting) * 100 : 0;
      row.innerHTML =
        '<span class="bar-name">' + algorithmLabel(result.algorithm) + "</span>" +
        '<span class="bar-track"><span class="bar-fill" style="width:' + share + '%"></span></span>' +
        '<span class="bar-value">' + fmt(result.averages.waiting) + "</span>";
      bars.appendChild(row);
    });
  }

  /* ---------- wiring ---------- */

  function bind() {
    $("processForm").addEventListener("submit", addProcessFromForm);
    $("runButton").addEventListener("click", runSchedule);
    $("clearButton").addEventListener("click", function () {
      state.processes = [];
      renderProcesses();
      showError($("formError"), "");
    });
    $("undoSampleButton").addEventListener("click", function () {
      loadSample("basic");
    });
    $("algorithmSelect").addEventListener("change", function () {
      var value = $("algorithmSelect").value;
      $("quantumField").style.display = value === "rr" || value === "all" ? "flex" : "none";
    });
  }

  renderSampleChips();
  bind();
  loadSample("basic");
  $("quantumField").style.display = "none";
  startEngine();
})();
