// Exact timing vocabulary from the local Caelestia AppearanceConfig.qml.
// Roles are an integration policy, not upstream defaults.
const curves = Object.freeze({
    emphasized: Object.freeze([0.05, 0, 2 / 15, 0.06, 1 / 6, 0.4, 5 / 24, 0.82, 0.25, 1, 1, 1]),
    emphasizedAccel: Object.freeze([0.3, 0, 0.8, 0.15, 1, 1]),
    emphasizedDecel: Object.freeze([0.05, 0.7, 0.1, 1, 1, 1]),
    standard: Object.freeze([0.2, 0, 0, 1, 1, 1]),
    standardAccel: Object.freeze([0.3, 0, 1, 1, 1, 1]),
    standardDecel: Object.freeze([0, 0, 0, 1, 1, 1]),
    expressiveFastSpatial: Object.freeze([0.42, 1.67, 0.21, 0.9, 1, 1]),
    expressiveDefaultSpatial: Object.freeze([0.38, 1.21, 0.22, 1, 1, 1]),
    expressiveEffects: Object.freeze([0.34, 0.8, 0.34, 1, 1, 1]),
});

const durations = Object.freeze({
    small: 200,
    normal: 400,
    large: 600,
    extraLarge: 1000,
    expressiveFastSpatial: 350,
    expressiveDefaultSpatial: 500,
    expressiveEffects: 200,
});

const roles = Object.freeze({
    feedback: Object.freeze({ curve: "expressiveEffects", duration: "expressiveEffects" }),
    selection: Object.freeze({ curve: "standard", duration: "expressiveFastSpatial" }),
    workspace: Object.freeze({ curve: "emphasized", duration: "normal" }),
    geometry: Object.freeze({ curve: "emphasized", duration: "expressiveDefaultSpatial" }),
    spatial: Object.freeze({ curve: "expressiveFastSpatial", duration: "expressiveFastSpatial" }),
    spatialLarge: Object.freeze({ curve: "expressiveDefaultSpatial", duration: "expressiveDefaultSpatial" }),
    enter: Object.freeze({ curve: "standardDecel", duration: "normal" }),
    exit: Object.freeze({ curve: "standardAccel", duration: "small" }),
    emphasizedEnter: Object.freeze({ curve: "emphasizedDecel", duration: "large" }),
    emphasizedExit: Object.freeze({ curve: "emphasizedAccel", duration: "normal" }),
    standard: Object.freeze({ curve: "standard", duration: "normal" }),
    long: Object.freeze({ curve: "emphasized", duration: "extraLarge" }),
 });

function roleOf(name) {
    return Object.prototype.hasOwnProperty.call(roles, name) ? roles[name] : roles.standard;
}

function spline(name) {
    return curves[roleOf(name).curve];
}

function milliseconds(name, pace) {
    return Math.round(durations[roleOf(name).duration] * Math.max(0, Number.isFinite(pace) ? pace : 1));
}

// Overrides are sparse, profile-local and resolved at the point of use. Unknown
// roles, inherited values and malformed input never change the base vocabulary.
function overrideFor(overrides, name) {
    const result = {};
    if (!Object.prototype.hasOwnProperty.call(roles, name) || !overrides
            || !Object.prototype.hasOwnProperty.call(overrides, name)) return result;
    const entry = overrides[name];
    if (!entry || typeof entry !== "object" || Array.isArray(entry)) return result;
    if (Number.isFinite(entry.scale) && entry.scale >= 0 && entry.scale <= 200)
        result.scale = Math.round(entry.scale);
    if (typeof entry.curve === "string" && Object.prototype.hasOwnProperty.call(curves, entry.curve))
        result.curve = entry.curve;
    return result;
}

function normalizedOverrides(overrides) {
    const result = {};
    for (const role of Object.keys(roles)) {
        const entry = overrideFor(overrides, role);
        if (Object.keys(entry).length) result[role] = entry;
    }
    return result;
}

function editOverride(overrides, role, field, value) {
    const result = normalizedOverrides(overrides);
    if (!Object.prototype.hasOwnProperty.call(roles, role) || !["scale", "curve"].includes(field)) return result;
    const entry = result[role] || {};
    if (value === null) delete entry[field];
    else entry[field] = value;
    result[role] = entry;
    return normalizedOverrides(result);
}

function resolvedSpline(name, caelestia, overrides) {
    const custom = overrideFor(overrides, name).curve;
    return custom ? curves[custom] : caelestia ? spline(name) : [];
}

function resolvedDuration(name, caelestia, pace, legacy, overrides) {
    if (!(pace > 0)) return 0;
    const base = caelestia ? milliseconds(name, pace) : Math.max(0, Number.isFinite(legacy) ? legacy : 0);
    const scale = overrideFor(overrides, name).scale ?? 100;
    return Math.round(base * scale / 100);
}

// Functions, rather than imported constant bindings, form the QML-facing API.
function roleNames() { return Object.keys(roles); }
function curveNames() { return Object.keys(curves); }
