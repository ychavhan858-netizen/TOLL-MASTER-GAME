(function () {
  "use strict";

  const VEHICLE_CAR = 1;
  const VEHICLE_BUS = 2;
  const STATUS_PLAYING = 0;
  const STATUS_VICTORY = 1;
  const STATUS_GAMEOVER = 2;

  let wasm = null;
  let api = {};
  let currentState = null;
  let selectedOffsets = [];
  let isAnimating = false;

  const dom = {
    levelSelect: document.getElementById("levelSelect"),
    hudRound: document.getElementById("hudRound"),
    hudOptimal: document.getElementById("hudOptimal"),
    hudScore: document.getElementById("hudScore"),
    hudQueueCount: document.getElementById("hudQueueCount"),
    hudUndoCount: document.getElementById("hudUndoCount"),
    hudExitedCount: document.getElementById("hudExitedCount"),
    statusBanner: document.getElementById("statusBanner"),
    statusMessage: document.getElementById("statusMessage"),
    queueContainer: document.getElementById("queueContainer"),
    queueEmptyHint: document.getElementById("queueEmptyHint"),
    exitContainer: document.getElementById("exitContainer"),
    exitEmptyHint: document.getElementById("exitEmptyHint"),
    selectedLoadBadge: document.getElementById("selectedLoadBadge"),
    tollBoothScene: document.getElementById("tollBoothScene"),
    trafficLight: document.getElementById("trafficLight"),
    barrierArm: document.getElementById("barrierArm"),
    gateActiveVehicles: document.getElementById("gateActiveVehicles"),
    busLoopBadge: document.getElementById("busLoopBadge"),
    btnSelect1: document.getElementById("btnSelect1"),
    btnSelect2: document.getElementById("btnSelect2"),
    btnGreedyHint: document.getElementById("btnGreedyHint"),
    btnGo: document.getElementById("btnGo"),
    btnUndo: document.getElementById("btnUndo"),
    btnRestart: document.getElementById("btnRestart"),
    addVehicleForm: document.getElementById("addVehicleForm"),
    newVehicleType: document.getElementById("newVehicleType"),
    newVehicleLabel: document.getElementById("newVehicleLabel"),
    dsaQueueSummary: document.getElementById("dsaQueueSummary"),
    dsaGreedySummary: document.getElementById("dsaGreedySummary"),
    editModal: document.getElementById("editModal"),
    editVehicleForm: document.getElementById("editVehicleForm"),
    editVehicleId: document.getElementById("editVehicleId"),
    editVehicleType: document.getElementById("editVehicleType"),
    editVehicleLabel: document.getElementById("editVehicleLabel"),
    btnCancelEdit: document.getElementById("btnCancelEdit"),
    endModal: document.getElementById("endModal"),
    endStars: document.getElementById("endStars"),
    endModalTitle: document.getElementById("endModalTitle"),
    endModalSubtitle: document.getElementById("endModalSubtitle"),
    endRounds: document.getElementById("endRounds"),
    endOptimal: document.getElementById("endOptimal"),
    endScore: document.getElementById("endScore"),
    btnEndUndo: document.getElementById("btnEndUndo"),
    btnEndRestart: document.getElementById("btnEndRestart"),
    btnEndNext: document.getElementById("btnEndNext"),
    rulesModal: document.getElementById("rulesModal"),
    btnRules: document.getElementById("btnRules"),
    btnCloseRules: document.getElementById("btnCloseRules"),
  };

  function bindWasmFunctions(module) {
    api = {
      initGame: module.cwrap("init_game", null, ["number"]),
      restartGame: module.cwrap("restart_game", null, []),
      addVehicle: module.cwrap("add_vehicle", "number", ["number", "string"]),
      updateVehicle: module.cwrap("update_vehicle", "number", ["number", "number", "string"]),
      deleteVehicle: module.cwrap("delete_vehicle", "number", ["number"]),
      processSelection: module.cwrap("process_selection", "number", ["number", "number", "number"]),
      undoAction: module.cwrap("undo_action", "number", []),
      getGreedyNextBatchSize: module.cwrap("get_greedy_next_batch_size", "number", []),
      getStateJson: module.cwrap("get_state_json", "string", []),
    };
  }

  function fetchState() {
    const raw = api.getStateJson();
    currentState = JSON.parse(raw);
    return currentState;
  }

  function autoClampSelection() {
    if (!currentState || currentState.queue.length === 0) {
      selectedOffsets = [];
      return;
    }
    selectedOffsets = selectedOffsets.filter((idx) => idx >= 0 && idx < currentState.queue.length);
    if (selectedOffsets.length === 0 && currentState.status === STATUS_PLAYING) {
      selectedOffsets = [0];
    }
  }

  function updateBanner(msg, errorCode, status) {
    dom.statusMessage.textContent = msg;
    dom.statusBanner.classList.remove("info", "success", "error");
    if (errorCode !== 0 || status === STATUS_GAMEOVER) {
      dom.statusBanner.classList.add("error");
    } else if (status === STATUS_VICTORY) {
      dom.statusBanner.classList.add("success");
    } else {
      dom.statusBanner.classList.add("info");
    }
  }

  function updateLoadBadge() {
    if (!currentState) return;
    let totalUnits = 0;
    for (const offset of selectedOffsets) {
      const v = currentState.queue[offset];
      if (v) totalUnits += v.units;
    }
    dom.selectedLoadBadge.textContent = `${totalUnits} / 2 Units`;
    dom.selectedLoadBadge.classList.remove("valid", "over");
    if (totalUnits > 2) {
      dom.selectedLoadBadge.classList.add("over");
    } else if (totalUnits > 0) {
      dom.selectedLoadBadge.classList.add("valid");
    }
  }

  function setTrafficLight(isGreen) {
    const red = dom.trafficLight.querySelector(".light.red");
    const green = dom.trafficLight.querySelector(".light.green");
    red.classList.toggle("on", !isGreen);
    green.classList.toggle("on", isGreen);
  }

  function createSpriteElement(vehicle) {
    const sprite = document.createElement("div");
    sprite.className = `vehicle-sprite ${vehicle.type === VEHICLE_BUS ? "bus" : "car"}`;
    sprite.textContent = vehicle.label;
    return sprite;
  }

  function renderQueue() {
    dom.queueContainer.innerHTML = "";
    const queue = currentState.queue;
    dom.queueEmptyHint.classList.toggle("hidden", queue.length > 0);

    queue.forEach((vehicle, offset) => {
      const card = document.createElement("div");
      card.className = "vehicle-card";
      if (offset === 0) card.classList.add("front-badge");
      if (selectedOffsets.includes(offset)) card.classList.add("selected");
      card.dataset.offset = String(offset);

      card.addEventListener("click", (e) => {
        if (e.target.closest(".vehicle-crud")) return;
        toggleVehicleSelection(offset);
      });

      const sprite = createSpriteElement(vehicle);
      card.appendChild(sprite);

      const meta = document.createElement("div");
      meta.className = "vehicle-meta";

      const unitPill = document.createElement("span");
      unitPill.className = "pill pill-unit";
      unitPill.textContent = `${vehicle.units}u`;
      meta.appendChild(unitPill);

      const passPill = document.createElement("span");
      passPill.className = "pill pill-pass";
      passPill.textContent =
        vehicle.type === VEHICLE_BUS
          ? `Pass ${vehicle.passesTotal - vehicle.passesRemaining + 1}/${vehicle.passesTotal}`
          : "1 Pass";
      meta.appendChild(passPill);

      card.appendChild(meta);

      const crudRow = document.createElement("div");
      crudRow.className = "vehicle-crud";

      const editBtn = document.createElement("button");
      editBtn.type = "button";
      editBtn.className = "icon-btn";
      editBtn.textContent = "Edit";
      editBtn.title = "Update vehicle";
      editBtn.addEventListener("click", () => openEditModal(vehicle));

      const delBtn = document.createElement("button");
      delBtn.type = "button";
      delBtn.className = "icon-btn del";
      delBtn.textContent = "Del";
      delBtn.title = "Delete vehicle";
      delBtn.addEventListener("click", () => handleDeleteVehicle(vehicle.id));

      crudRow.appendChild(editBtn);
      crudRow.appendChild(delBtn);
      card.appendChild(crudRow);

      dom.queueContainer.appendChild(card);
    });
  }

  function renderExited() {
    dom.exitContainer.innerHTML = "";
    const exited = currentState.exited;
    dom.exitEmptyHint.classList.toggle("hidden", exited.length > 0);

    exited.forEach((item) => {
      const chip = document.createElement("div");
      chip.className = `exited-chip ${item.type === VEHICLE_BUS ? "bus" : "car"}`;
      chip.textContent = `${item.label} (R${item.exitRound})`;
      dom.exitContainer.appendChild(chip);
    });
  }

  function renderEndModal() {
    if (currentState.status === STATUS_PLAYING) {
      dom.endModal.classList.add("hidden");
      return;
    }

    dom.endRounds.textContent = String(currentState.round);
    dom.endOptimal.textContent = String(currentState.optimalRounds);
    dom.endScore.textContent = String(currentState.score);
    dom.btnEndUndo.disabled = currentState.undoCount === 0;

    if (currentState.status === STATUS_VICTORY) {
      const diff = currentState.round - currentState.optimalRounds;
      const stars = diff <= 0 ? "★★★" : diff === 1 ? "★★☆" : "★☆☆";
      dom.endStars.textContent = stars;
      dom.endModalTitle.textContent = "Toll Plaza Cleared!";
      dom.endModalSubtitle.textContent =
        diff <= 0
          ? "Perfect! You matched the C Greedy Algorithm's minimum rounds!"
          : `Cleared all vehicles (${diff} round${diff > 1 ? "s" : ""} above optimal).`;
      const hasNext = currentState.level >= 1 && currentState.level < 5;
      dom.btnEndNext.classList.toggle("hidden", !hasNext);
    } else {
      dom.endStars.textContent = "✕✕✕";
      dom.endModalTitle.textContent = "Shift Over — Out of Rounds";
      dom.endModalSubtitle.textContent =
        "Vehicles remained in the queue when the round limit expired. Undo or Restart!";
      dom.btnEndNext.classList.add("hidden");
    }

    dom.endModal.classList.remove("hidden");
  }

  function render() {
    fetchState();
    autoClampSelection();

    dom.levelSelect.value = String(currentState.level);
    dom.hudRound.textContent = `${currentState.round} / ${currentState.maxRounds}`;
    dom.hudOptimal.textContent = String(currentState.optimalRounds);
    dom.hudScore.textContent = String(currentState.score);
    dom.hudQueueCount.textContent = String(currentState.queue.length);
    dom.hudUndoCount.textContent = String(currentState.undoCount);
    dom.hudExitedCount.textContent = String(currentState.exited.length);

    dom.btnUndo.disabled = currentState.undoCount === 0 || isAnimating;
    dom.btnUndo.textContent = `UNDO (${currentState.undoCount})`;
    dom.btnGo.disabled =
      isAnimating ||
      currentState.status !== STATUS_PLAYING ||
      currentState.queue.length === 0;

    updateBanner(currentState.message, currentState.errorCode, currentState.status);
    updateLoadBadge();
    renderQueue();
    renderExited();

    const qText = currentState.queue
      .map((v, i) => `#${i + 1}:${v.label}(${v.units}u,${v.passesRemaining}p)`)
      .join(" | ");
    dom.dsaQueueSummary.textContent = qText ? `[${qText}]` : "[EMPTY]";
    dom.dsaGreedySummary.textContent = `Min remaining rounds: ${currentState.greedyRemaining} | Recommended front batch: ${currentState.greedyNextBatch}`;

    renderEndModal();
  }

  function toggleVehicleSelection(offset) {
    if (isAnimating) return;
    const exists = selectedOffsets.indexOf(offset);
    if (exists >= 0) {
      selectedOffsets.splice(exists, 1);
    } else {
      selectedOffsets.push(offset);
      selectedOffsets.sort((a, b) => a - b);
    }
    renderQueue();
    updateLoadBadge();
  }

  function selectFront(count) {
    if (!currentState || currentState.queue.length === 0 || isAnimating) return;
    const limit = Math.min(count, currentState.queue.length);
    selectedOffsets = [];
    for (let i = 0; i < limit; i++) {
      selectedOffsets.push(i);
    }
    renderQueue();
    updateLoadBadge();
  }

  function showGateErrorFeedback() {
    setTrafficLight(false);
    dom.tollBoothScene.classList.remove("shake");
    void dom.tollBoothScene.offsetWidth;
    dom.tollBoothScene.classList.add("shake");
    setTimeout(() => {
      setTrafficLight(true);
      dom.tollBoothScene.classList.remove("shake");
    }, 650);
  }

  function playDispatchAnimation(dispatchedVehicles, busReturning, onDone) {
    isAnimating = true;
    dom.btnGo.disabled = true;
    dom.btnUndo.disabled = true;
    setTrafficLight(true);
    dom.barrierArm.classList.add("open");

    dom.gateActiveVehicles.innerHTML = "";
    dispatchedVehicles.forEach((v) => {
      dom.gateActiveVehicles.appendChild(createSpriteElement(v));
    });

    selectedOffsets.forEach((offset) => {
      const card = dom.queueContainer.querySelector(`[data-offset="${offset}"]`);
      if (card) card.classList.add("dispatching");
    });

    if (busReturning) {
      dom.busLoopBadge.classList.remove("hidden");
    }

    setTimeout(() => {
      dom.barrierArm.classList.remove("open");
      dom.busLoopBadge.classList.add("hidden");
      dom.gateActiveVehicles.innerHTML = '<span class="gate-placeholder">Ready</span>';
      isAnimating = false;
      onDone();
    }, 560);
  }

  function handleDispatch() {
    if (!currentState || isAnimating) return;

    const selCount = selectedOffsets.length;
    const idx0 = selCount >= 1 ? selectedOffsets[0] : -1;
    const idx1 = selCount >= 2 ? selectedOffsets[1] : -1;

    /* Snapshot visual info before C modifies state only if valid; C decides validity */
    const previewVehicles = selectedOffsets
      .map((idx) => currentState.queue[idx])
      .filter(Boolean);
    const prevQueueIds = currentState.queue.map((v) => v.id);

    const ok = api.processSelection(idx0, idx1, selCount);
    if (!ok) {
      render();
      showGateErrorFeedback();
      return;
    }

    const nextState = JSON.parse(api.getStateJson());
    const busReturning =
      previewVehicles.length === 1 &&
      previewVehicles[0].type === VEHICLE_BUS &&
      previewVehicles[0].passesRemaining > 1 &&
      nextState.queue.some((v) => v.id === prevQueueIds[0]);

    selectedOffsets = [];
    playDispatchAnimation(previewVehicles, busReturning, () => {
      render();
      if (busReturning) {
        const lastCard = dom.queueContainer.lastElementChild;
        if (lastCard) lastCard.classList.add("returning-bus");
      }
    });
  }

  function handleUndo() {
    if (isAnimating) return;
    api.undoAction();
    selectedOffsets = [];
    render();
  }

  function handleRestart() {
    if (isAnimating) return;
    api.restartGame();
    selectedOffsets = [];
    render();
  }

  function handleAddVehicle(e) {
    e.preventDefault();
    if (isAnimating) return;
    const type = parseInt(dom.newVehicleType.value, 10);
    const label = dom.newVehicleLabel.value.trim();
    const id = api.addVehicle(type, label);
    if (id > 0) {
      dom.newVehicleLabel.value = "";
    }
    render();
  }

  function openEditModal(vehicle) {
    if (isAnimating) return;
    dom.editVehicleId.value = String(vehicle.id);
    dom.editVehicleType.value = String(vehicle.type);
    dom.editVehicleLabel.value = vehicle.label;
    dom.editModal.classList.remove("hidden");
  }

  function handleUpdateVehicle(e) {
    e.preventDefault();
    const id = parseInt(dom.editVehicleId.value, 10);
    const newType = parseInt(dom.editVehicleType.value, 10);
    const newLabel = dom.editVehicleLabel.value.trim();
    api.updateVehicle(id, newType, newLabel);
    dom.editModal.classList.add("hidden");
    render();
  }

  function handleDeleteVehicle(id) {
    if (isAnimating) return;
    api.deleteVehicle(id);
    selectedOffsets = [];
    render();
  }

  function handleGreedyHint() {
    if (!currentState || currentState.queue.length === 0 || isAnimating) return;
    const batch = api.getGreedyNextBatchSize();
    selectFront(batch);
    updateBanner(
      `Greedy Hint: Dispatch ${batch} front vehicle(s) to minimize total toll rounds (${currentState.greedyRemaining} left).`,
      0,
      currentState.status
    );
  }

  function wireEvents() {
    dom.levelSelect.addEventListener("change", () => {
      const lvl = parseInt(dom.levelSelect.value, 10);
      api.initGame(lvl);
      selectedOffsets = [];
      render();
    });

    dom.btnSelect1.addEventListener("click", () => selectFront(1));
    dom.btnSelect2.addEventListener("click", () => selectFront(2));
    dom.btnGreedyHint.addEventListener("click", handleGreedyHint);
    dom.btnGo.addEventListener("click", handleDispatch);
    dom.btnUndo.addEventListener("click", handleUndo);
    dom.btnRestart.addEventListener("click", handleRestart);
    dom.addVehicleForm.addEventListener("submit", handleAddVehicle);

    dom.btnCancelEdit.addEventListener("click", () => dom.editModal.classList.add("hidden"));
    dom.editVehicleForm.addEventListener("submit", handleUpdateVehicle);

    dom.btnEndUndo.addEventListener("click", handleUndo);
    dom.btnEndRestart.addEventListener("click", handleRestart);
    dom.btnEndNext.addEventListener("click", () => {
      const nextLvl = Math.min(5, (currentState ? currentState.level : 1) + 1);
      api.initGame(nextLvl);
      selectedOffsets = [];
      render();
    });

    dom.btnRules.addEventListener("click", () => dom.rulesModal.classList.remove("hidden"));
    dom.btnCloseRules.addEventListener("click", () => dom.rulesModal.classList.add("hidden"));
  }

  async function bootstrap() {
    try {
      if (typeof createTollMasterModule !== "function") {
        throw new Error("Emscripten module factory createTollMasterModule not found.");
      }
      wasm = await createTollMasterModule();
      bindWasmFunctions(wasm);
      wireEvents();
      api.initGame(1);
      render();
    } catch (err) {
      updateBanner(`Failed to load WebAssembly module: ${err.message}`, 1, STATUS_PLAYING);
      console.error(err);
    }
  }

  bootstrap();
})();
