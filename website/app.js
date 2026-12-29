/* XOS presentation layer. Monad resolves every compiled profile. */
"use strict";

const $ = (id) => document.getElementById(id);
const node = (tag, className, text) => {
  const element = document.createElement(tag);
  if (className) element.className = className;
  if (text !== undefined) element.textContent = text;
  return element;
};
const formatBytes = (bytes) => {
  if (bytes === null || bytes === undefined) return "Not built";
  if (bytes >= 1024 ** 3) return `${(bytes / 1024 ** 3).toFixed(2)} GiB`;
  return `${(bytes / 1024 ** 2).toFixed(1)} MiB`;
};
const formatTime = (seconds) => seconds === null || seconds === undefined ? "Not measured" : `${seconds.toFixed(1)} s`;
const state = { profiles: [], releases: [], selected: null, filter: "all", search: "", zoom: 1, source: "", draft: null };

function releaseFor(id) {
  return state.releases.find((release) => release.profile === id);
}

function matches(profile) {
  const desktop = profile.manifest?.desktop;
  const filter = state.filter === "all" || (state.filter === "desktop" && desktop) ||
    (state.filter === "console" && !desktop) || (state.filter === "built" && releaseFor(profile.id));
  const text = `${profile.name} ${profile.summary} ${(profile.manifest?.packages || []).map((p) => p.nix).join(" ")}`.toLowerCase();
  return filter && text.includes(state.search.toLowerCase());
}

function graphPositions(profiles) {
  const children = new Map(profiles.map((profile) => [profile.id, []]));
  for (const profile of profiles) if (children.has(profile.parent)) children.get(profile.parent).push(profile);
  const positions = new Map();
  let leaf = 0;
  function visit(profile, depth, seen = new Set()) {
    if (seen.has(profile.id)) return;
    const branch = children.get(profile.id) || [];
    const next = new Set([...seen, profile.id]);
    for (const child of branch) visit(child, depth + 1, next);
    const y = branch.length ? branch.reduce((sum, child) => sum + positions.get(child.id).y, 0) / branch.length : 100 + leaf++ * 145;
    positions.set(profile.id, { x: 55 + depth * 290, y });
  }
  for (const root of profiles.filter((profile) => !profile.parent || !children.has(profile.parent))) visit(root, 0);
  return positions;
}

function renderGraph() {
  const graph = $("lineage-graph");
  graph.replaceChildren();
  const all = state.draft ? [...state.profiles, state.draft] : state.profiles;
  const matched = all.filter(matches);
  const visible = new Set(matched.flatMap((profile) => profile.ancestry || [profile.id]));
  const profiles = all.filter((profile) => visible.has(profile.id));
  $("graph-empty").hidden = matched.length !== 0;
  const positions = graphPositions(profiles);
  const height = Math.max(580, ...Array.from(positions.values(), (point) => point.y + 120));
  const width = Math.max(1000, ...Array.from(positions.values(), (point) => point.x + 230));
  graph.style.width = `${width}px`;
  graph.style.height = `${height}px`;
  graph.style.transform = `scale(${state.zoom})`;
  const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
  svg.setAttribute("width", width);
  svg.setAttribute("height", height);
  svg.setAttribute("aria-hidden", "true");
  svg.style.position = "absolute";
  svg.style.inset = "0";
  for (const profile of profiles) {
    if (!positions.has(profile.parent)) continue;
    const from = positions.get(profile.parent), to = positions.get(profile.id);
    const path = document.createElementNS(svg.namespaceURI, "path");
    path.setAttribute("class", "lineage-edge");
    path.setAttribute("d", `M${from.x + 190},${from.y + 37} C${from.x + 245},${from.y + 37} ${to.x - 55},${to.y + 37} ${to.x},${to.y + 37}`);
    path.setAttribute("fill", "none");
    path.style.stroke = profile.accent;
    svg.append(path);
  }
  graph.append(svg);
  for (const profile of profiles) {
    const position = positions.get(profile.id);
    if (!position) continue;
    const button = node("button", `profile-node ${releaseFor(profile.id) ? "built" : "definition"}${profile.id === state.selected ? " selected" : ""}`);
    button.type = "button";
    button.dataset.profile = profile.id;
    button.dataset.parent = profile.parent;
    button.setAttribute("aria-pressed", String(profile.id === state.selected));
    button.setAttribute("aria-label", `${profile.name}, ${profile.draft ? "draft" : releaseFor(profile.id) ? "built image" : "definition"}`);
    button.style.left = `${position.x}px`;
    button.style.top = `${position.y}px`;
    button.style.setProperty("--node-accent", profile.accent);
    button.style.setProperty("--profile-accent", profile.accent);
    if (!matches(profile)) button.style.opacity = "0.55";
    button.append(node("span", "node-label", profile.name), node("span", "node-meta", profile.draft ? "DRAFT / COMPILE FIRST" : releaseFor(profile.id) ? "IMAGE BUILT" : `${profile.manifest.packages.length} PACKAGES / DEFINITION`));
    button.addEventListener("click", () => selectProfile(profile.id));
    button.addEventListener("keydown", (event) => {
      let target;
      if (event.key === "ArrowLeft") target = profile.parent;
      if (event.key === "ArrowRight") target = profiles.find((item) => item.parent === profile.id)?.id;
      if (event.key === "ArrowDown" || event.key === "ArrowUp") {
        const index = profiles.findIndex((item) => item.id === profile.id);
        target = profiles[(index + (event.key === "ArrowDown" ? 1 : -1) + profiles.length) % profiles.length]?.id;
      }
      if (target) {
        event.preventDefault();
        selectProfile(target);
        graph.querySelector(`[data-profile="${target}"]`)?.focus();
      }
    });
    graph.append(button);
  }
}

function addStat(label, value) {
  const stat = node("div", "stat");
  stat.append(node("span", "stat-value", value), node("span", "stat-label", label));
  $("profile-stats").append(stat);
}

function renderInspector(profile) {
  const release = releaseFor(profile.id);
  $("inspector-tag").textContent = profile.draft ? "DRAFT / NOT COMPILED" : release ? "RECORDED BUILD" : "MONAD DEFINITION";
  $("inspector-title").textContent = profile.name;
  $("inspector-description").textContent = profile.summary;
  $("profile-ancestry").textContent = (profile.ancestry || []).join(" / ");
  $("profile-stats").replaceChildren();
  addStat("Packages", profile.draft ? "Compile first" : String(profile.manifest.packages.length));
  addStat("ISO size", formatBytes(release?.bytes));
  addStat("Build time", formatTime(release?.build_seconds));
  addStat("Desktop boot", release?.verification?.desktop_boot ? "Passed" : "Not verified");
  if (profile.manifest?.machine) {
    addStat("Hostname", profile.manifest.machine.hostname);
    addStat("Timezone", profile.manifest.machine.timezone);
    addStat("Locale", profile.manifest.machine.locale);
  }
  $("package-list").replaceChildren();
  for (const item of (profile.manifest?.packages || []).slice(0, 12)) $("package-list").append(node("span", "chip", item.nix));
  const remainder = (profile.manifest?.packages.length || 0) - 12;
  if (remainder > 0) $("package-list").append(node("span", "chip", `+${remainder} in declaration`));
  $("build-command").textContent = `make iso PROFILE=${profile.id}`;
  $("fork-parent").textContent = `Parent: ${profile.id}`;
  $("profile-actions").replaceChildren();
  if (release) {
    const download = node("a", "button primary", "Download ISO");
    download.href = release.download;
    download.download = release.filename;
    const checksum = node("a", "button secondary", "SHA-256");
    checksum.href = release.checksum;
    checksum.download = `${release.filename}.sha256`;
    $("profile-actions").append(download, checksum);
    $("release-note").textContent = `SHA-256 ${release.sha256.slice(0, 20)}… / source ${release.source_sha256.slice(0, 12)}. ${release.verification?.desktop_boot ? "Desktop boot verified." : "Build artifact; laptop installation is not verified."}`;
  } else {
    const unavailable = node("button", "button secondary", "No ISO built yet");
    unavailable.disabled = true;
    $("profile-actions").append(unavailable);
    $("release-note").textContent = profile.draft ? "Export this definition and compile it with Monad before building." : "This is a declared profile. Build it locally to create a downloadable image and its evidence record.";
  }
  $("profile-source").textContent = profile.draft ? profile.source : profileSnippet(profile);
}

function profileSnippet(profile) {
  const declaration = state.source.split("\n").find((line) => line.includes(`(Profile ${JSON.stringify(profile.id)} `));
  return `;; ${profile.name} / ${profile.ancestry.join(" / ")}\n;; Build: make iso PROFILE=${profile.id}\n\n${declaration ? declaration.trim() : state.source}`;
}

function selectProfile(identifier) {
  const profile = [...state.profiles, ...(state.draft ? [state.draft] : [])].find((item) => item.id === identifier);
  if (!profile) return;
  state.selected = identifier;
  history.replaceState(null, "", `#profile=${identifier}`);
  renderGraph();
  renderInspector(profile);
}

function renderComparison() {
  $("comparison-body").replaceChildren();
  for (const profile of state.profiles) {
    const release = releaseFor(profile.id);
    const row = node("tr");
    for (const value of [profile.name, String(profile.manifest.packages.length), formatBytes(release?.bytes), formatTime(release?.build_seconds), release?.verification?.desktop_boot ? "Passed" : "Not verified"]) row.append(node("td", "", value));
    $("comparison-body").append(row);
  }
}

function forkDeclaration(parent, identifier, name, attributes) {
  const q = JSON.stringify;
  const additions = attributes.length ? `(list ${attributes.map((attr) => `(Package ${q(attr)} "Custom profile package")`).join(" ")})` : "(list)";
  const services = `(profile-services profiles ${q(parent.id)})`;
  const declaration = `\n\n;; Your XOS branch. Its parent and package differences are resolved by Monad.\ndefine custom-profile :: Profile\n  Profile ${q(identifier)} ${q(name)} ${q(parent.id)} "A personal XOS edition." ${q(parent.accent)} ${additions} (list) ${parent.manifest.desktop ? "True" : "False"} ${services} nil\n\nshow (emit-profiles xos (append profiles (list custom-profile)))\n`;
  const marker = "show (emit-profiles xos profiles)";
  if (!state.source.includes(marker)) throw new Error("The declaration format changed. Download profiles.mon and add your typed Profile value manually.");
  return state.source.replace(marker, declaration);
}

async function copyCommand() {
  const command = $("build-command").textContent;
  try {
    await navigator.clipboard.writeText(command);
    $("copy-command").textContent = "Copied";
  } catch (_) {
    const range = document.createRange();
    range.selectNodeContents($("build-command"));
    const selection = getSelection(); selection.removeAllRanges(); selection.addRange(range);
    $("copy-command").textContent = "Select + copy";
  }
  setTimeout(() => { $("copy-command").textContent = "Copy"; }, 1800);
}

async function initialize() {
  const responses = await Promise.all([fetch("/profiles.json"), fetch("/releases.json"), fetch("/profiles.mon")]);
  if (responses.some((response) => !response.ok)) throw new Error("The profile catalogue could not be loaded.");
  const [catalogue, releases, source] = await Promise.all([responses[0].json(), responses[1].json(), responses[2].text()]);
  state.profiles = catalogue.profiles;
  state.releases = releases;
  state.source = source;
  $("catalogue-status").textContent = `${state.profiles.length} declared profiles / ${releases.length} recorded images / prototype`;
  for (const button of document.querySelectorAll("[data-filter]")) button.addEventListener("click", () => {
    state.filter = button.dataset.filter;
    for (const sibling of document.querySelectorAll("[data-filter]")) {
      const active = sibling === button;
      sibling.classList.toggle("active", active); sibling.setAttribute("aria-pressed", String(active));
    }
    renderGraph();
  });
  $("profile-search").addEventListener("input", (event) => { state.search = event.target.value; renderGraph(); });
  $("copy-command").addEventListener("click", copyCommand);
  for (const [id, change] of [["zoom-in", 0.15], ["zoom-out", -0.15], ["zoom-reset", 0]]) $(id).addEventListener("click", () => {
    state.zoom = change === 0 ? 1 : Math.max(0.55, Math.min(1.6, state.zoom + change)); renderGraph();
  });
  $("fork-name").addEventListener("input", (event) => {
    if (!$("fork-id").dataset.edited) $("fork-id").value = event.target.value.toLowerCase().replace(/[^a-z0-9]+/g, "-").replace(/^-|-$/g, "").slice(0, 32);
  });
  $("fork-id").addEventListener("input", () => { $("fork-id").dataset.edited = "true"; });
  $("fork-form").addEventListener("submit", (event) => {
    event.preventDefault();
    const identifier = $("fork-id").value.trim(), name = $("fork-name").value.trim();
    const parent = state.profiles.find((item) => item.id === state.selected);
    const attributes = $("fork-packages").value.trim().split(/\s+/).filter(Boolean);
    if (!parent || !/^[a-z][a-z0-9-]{0,31}$/.test(identifier) || !name || state.profiles.some((item) => item.id === identifier)) {
      $("fork-feedback").textContent = "Select a compiled parent and use a new lowercase profile identifier."; return;
    }
    if (attributes.some((attribute) => !/^[A-Za-z0-9_-]+(?:\.[A-Za-z0-9_-]+)*$/.test(attribute))) {
      $("fork-feedback").textContent = "Package attributes must be simple names, optionally separated by dots."; return;
    }
    try {
      const source = forkDeclaration(parent, identifier, name, [...new Set(attributes)]);
      state.draft = { id: identifier, name, parent: parent.id, summary: "A draft branch. Monad must compile it before packages and measurements are resolved.", accent: parent.accent, ancestry: [...parent.ancestry, identifier], draft: true, source };
      state.filter = "all"; state.search = ""; $("profile-search").value = "";
      const blob = new Blob([source], { type: "text/plain;charset=utf-8" });
      const link = node("a"); link.href = URL.createObjectURL(blob); link.download = "profiles.mon"; link.click();
      setTimeout(() => URL.revokeObjectURL(link.href), 1000);
      selectProfile(identifier);
      $("fork-feedback").textContent = `Exported profiles.mon. Review it in your checkout, run make run ARGS=--configure, then make iso PROFILE=${identifier}.`;
    } catch (error) { $("fork-feedback").textContent = error.message; }
  });
  renderComparison();
  const requested = location.hash.startsWith("#profile=") ? location.hash.slice(9) : catalogue.default;
  selectProfile(state.profiles.some((profile) => profile.id === requested) ? requested : catalogue.default);
}

initialize().catch((error) => {
  $("catalogue-status").textContent = "Catalogue unavailable";
  $("graph-empty").hidden = false;
  $("graph-empty").textContent = error.message;
});
