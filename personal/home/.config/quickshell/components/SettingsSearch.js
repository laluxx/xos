// Stable, read-only destinations. Opening a result never changes a preference.
// Labels are translated by the caller; English keywords remain searchable.
const targets = [
    {"id": "launcherArtwork","section":"launcher","tab":"appearance","label":"Full-color application icons and thumbnails","keywords":"launcher classic OLED monochrome logos artwork app icons", "fallback":""},
    {"id": "islandHeaderTiles","section":"island","tab":"utilities","label":"Decorative header icon tiles","keywords":"island classic minimal header glyph accent appearance", "fallback":""},
    {"id": "launcherClearButton", "section": "launcher", "tab": "appearance", "label": "Clear search button", "keywords": "launcher OLED monochrome minimal Clear search button", "fallback": ""},
    {"id": "launcherHelpButton", "section": "launcher", "tab": "appearance", "label": "Keyboard help button", "keywords": "launcher OLED monochrome minimal Keyboard help button", "fallback": ""},
    {"id": "launcherButtonColors", "section": "launcher", "tab": "appearance", "label": "Colored buttons", "keywords": "launcher OLED monochrome minimal Colored buttons", "fallback": ""},
    {"id": "annotationOled", "section": "island", "tab": "utilities", "label": "OLED toolbar", "keywords": "annotation drawing overlay toolbar OLED toolbar", "fallback": ""},
    {"id": "annotationToolLabels", "section": "island", "tab": "utilities", "label": "Text tool labels", "keywords": "annotation drawing overlay toolbar Text tool labels", "fallback": ""},
    {"id": "annotationToolbar", "section": "island", "tab": "utilities", "label": "Show toolbar on open", "keywords": "annotation drawing overlay toolbar Show toolbar on open", "fallback": ""},
    {"id": "annotationHints", "section": "island", "tab": "utilities", "label": "Show keyboard hints", "keywords": "annotation drawing overlay toolbar Show keyboard hints", "fallback": ""},
    {"id": "launcherResultIcons", "section": "launcher", "tab": "appearance", "label": "Result icons", "keywords": "launcher minimal appearance Result icons", "fallback": ""},
    {"id": "launcherSourceLabels", "section": "launcher", "tab": "appearance", "label": "Universal source labels", "keywords": "launcher minimal appearance Universal source labels", "fallback": ""},
    {"id": "launcherPinnedMarks", "section": "launcher", "tab": "appearance", "label": "Pinned application marks", "keywords": "launcher minimal appearance Pinned application marks", "fallback": ""},
    {"id": "launcherSelectionStrength", "section": "launcher", "tab": "appearance", "label": "Selection tint strength", "keywords": "launcher minimal appearance Selection tint strength", "fallback": ""},
    {"id": "launcherGlobalDefault", "section": "launcher", "tab": "appearance", "label": "Global search by default", "keywords": "super space command palette all sources", "fallback": ""},
    {"id": "launcherGlobalFuzzy", "section": "launcher", "tab": "appearance", "label": "Forgiving search", "keywords": "typo tolerant fuzzy relevance", "fallback": ""},
    {"id": "launcherSourceBar", "section": "launcher", "tab": "appearance", "label": "Always show source controls", "keywords": "source scope filter group toolbar", "fallback": ""},
    {"id": "launcherGlobalWeb", "section": "launcher", "tab": "appearance", "label": "Offer web search when empty", "keywords": "browser fallback no matches", "fallback": ""},
    {"id": "launcherSearchLocations", "section": "launcher", "tab": "appearance", "label": "Search saved folders", "keywords": "files home bookmarks directories locations search", "fallback": ""},
    {"id": "launcherSearchTop", "section": "launcher", "tab": "appearance", "label": "Search field above results", "keywords": "top bottom input layout command palette", "fallback": ""},
    {"id": "launcherEnterHint", "section": "launcher", "tab": "appearance", "label": "Selected result Enter hint", "keywords": "enter return keyboard result indicator", "fallback": ""},
    {"id": "launcherOled", "section": "launcher", "tab": "appearance", "label": "OLED black surface", "keywords": "launcher appearance OLED minimal smooth motion oled black surface", "fallback": ""},
    {"id": "launcherModeRail", "section": "launcher", "tab": "appearance", "label": "Mode rail", "keywords": "launcher appearance OLED minimal smooth motion mode rail", "fallback": ""},
    {"id": "launcherExtraActions", "section": "launcher", "tab": "appearance", "label": "Extra action buttons", "keywords": "launcher appearance OLED minimal smooth motion extra action buttons", "fallback": ""},
    {"id": "launcherSubtitles", "section": "launcher", "tab": "appearance", "label": "Result subtitles", "keywords": "launcher appearance OLED minimal smooth motion result subtitles", "fallback": ""},
    {"id": "launcherSemanticColors", "section": "launcher", "tab": "appearance", "label": "Semantic accents", "keywords": "launcher appearance OLED minimal smooth motion semantic accents", "fallback": ""},
    {"id": "launcherIconTiles", "section": "launcher", "tab": "appearance", "label": "Tinted icon tiles", "keywords": "launcher appearance OLED minimal smooth motion tinted icon tiles", "fallback": ""},
    {"id": "launcherSelectionOutline", "section": "launcher", "tab": "appearance", "label": "Selection outline", "keywords": "launcher appearance OLED minimal smooth motion selection outline", "fallback": ""},
    {"id": "launcherSelectionMarker", "section": "launcher", "tab": "appearance", "label": "Selection marker", "keywords": "launcher appearance OLED minimal smooth motion selection marker", "fallback": ""},
    {"id": "launcherHoverSelect", "section": "launcher", "tab": "appearance", "label": "Pointer movement selects", "keywords": "launcher appearance OLED minimal smooth motion pointer movement selects", "fallback": ""},
    {"id": "launcherSearchRound", "section": "launcher", "tab": "appearance", "label": "Pill-shaped search field", "keywords": "launcher appearance OLED minimal smooth motion pill-shaped search field", "fallback": ""},
    {"id": "launcherMotionSpeed", "section": "launcher", "tab": "appearance", "label": "Selection motion duration", "keywords": "launcher appearance OLED minimal smooth motion selection motion duration", "fallback": ""},
    {"id":"terminal-cursor","section":"island","tab":"utilities","label":"Terminal cursor shape","keywords":"terminal cursor underline block bar appearance","fallback":""},
    {"id":"island-content-slide","section":"island","tab":"utilities","label":"Directional panel reveal","keywords":"motion animation transitions slide island navigation","fallback":""},
    {"id":"reader-log-size","section":"island","tab":"utilities","label":"Log text size","keywords":"reader reading logs command diagnostics font zoom","fallback":""},
    {"id":"reader-follow-tail","section":"island","tab":"utilities","label":"Follow live log output","keywords":"reader command scrolling tail follow","fallback":""},
    {"id": "island-navigation-history", "section": "island", "tab": "utilities", "label": "Panel history limit", "keywords": "navigation back island history", "fallback": ""},
    {"id": "island-restore-focus", "section": "island", "tab": "utilities", "label": "Restore panel focus", "keywords": "keyboard navigation back focus", "fallback": ""},
    {"id": "island-context-actions", "section": "island", "tab": "utilities", "label": "Show contextual handoffs", "keywords": "files terminal working directory contextual actions", "fallback": ""},
    {"id": "terminal-sessions", "section": "island", "tab": "utilities", "label": "Maximum terminal sessions", "keywords": "terminal tabs limit", "fallback": ""},
    {"id": "terminal-history", "section": "island", "tab": "utilities", "label": "Terminal scrollback", "keywords": "terminal history lines", "fallback": ""},
    {"id": "terminal-colors", "section": "island", "tab": "utilities", "label": "Terminal ANSI colors", "keywords": "terminal color palette style", "fallback": ""},
    {"id": "terminal-keep", "section": "island", "tab": "utilities", "label": "Keep terminal alive", "keywords": "terminal background session", "fallback": ""},
    {"id": "terminal-font", "section": "island", "tab": "utilities", "label": "Terminal font size", "keywords": "terminal monospace text", "fallback": ""},
    {"id": "terminal-rate", "section": "island", "tab": "utilities", "label": "Terminal update rate", "keywords": "terminal refresh performance", "fallback": ""},
    {"id": "terminal-width", "section": "island", "tab": "utilities", "label": "Terminal width", "keywords": "terminal island size", "fallback": ""},
    {"id": "terminal-height", "section": "island", "tab": "utilities", "label": "Terminal height", "keywords": "terminal island size", "fallback": ""},
    {"id": "files-hidden", "section": "island", "tab": "utilities", "label": "Show hidden files", "keywords": "file browser hidden dotfiles", "fallback": ""},
    {"id": "files-sort", "section": "island", "tab": "utilities", "label": "File sort order", "keywords": "name modified size folders", "fallback": ""},
    {"id": "files-details", "section": "island", "tab": "utilities", "label": "Show file details", "keywords": "size metadata date", "fallback": ""},
    {"id": "files-thumbnails", "section": "island", "tab": "utilities", "label": "Image thumbnails", "keywords": "preview raster image", "fallback": ""},
    {"id": "files-width", "section": "island", "tab": "utilities", "label": "File browser width", "keywords": "file picker width", "fallback": ""},
    {"id": "files-height", "section": "island", "tab": "utilities", "label": "File browser height", "keywords": "file picker height", "fallback": ""},
    {"id": "changelog-font", "section": "island", "tab": "utilities", "label": "Changelog text size", "keywords": "release version notes typography", "fallback": ""},
    {"id": "changelog-width", "section": "island", "tab": "utilities", "label": "Changelog width", "keywords": "release version notes", "fallback": ""},
    {"id": "changelog-height", "section": "island", "tab": "utilities", "label": "Changelog height", "keywords": "release version notes", "fallback": ""},

    {"id": "visualizer-profiles", "section": "widgets", "tab": "", "label": "Visualizer profiles", "keywords": "audio visualizer spectrum profile dynamics visualizer profiles", "fallback": ""},
    {"id": "visualizer-audioadaptive", "section": "widgets", "tab": "", "label": "Adaptive visual gain", "keywords": "audio visualizer spectrum profile dynamics adaptive visual gain", "fallback": ""},
    {"id": "visualizer-audiofocus", "section": "widgets", "tab": "", "label": "Transient frequency emphasis", "keywords": "audio visualizer spectrum profile dynamics transient frequency emphasis", "fallback": ""},
    {"id": "visualizer-audiotarget", "section": "widgets", "tab": "", "label": "Target visual energy", "keywords": "audio visualizer spectrum profile dynamics target visual energy", "fallback": ""},
    {"id": "visualizer-audioadapttime", "section": "widgets", "tab": "", "label": "Gain adaptation time", "keywords": "audio visualizer spectrum profile dynamics gain adaptation time", "fallback": ""},
    {"id": "visualizer-audiomaxgain", "section": "widgets", "tab": "", "label": "Adaptive gain limit", "keywords": "audio visualizer spectrum profile dynamics adaptive gain limit", "fallback": ""},
    {"id": "visualizer-audiotransient", "section": "widgets", "tab": "", "label": "Transient emphasis", "keywords": "audio visualizer spectrum profile dynamics transient emphasis", "fallback": ""},
    {"id": "visualizer-audiothreshold", "section": "widgets", "tab": "", "label": "Transient threshold", "keywords": "audio visualizer spectrum profile dynamics transient threshold", "fallback": ""},
    {"id": "visualizer-audiodecay", "section": "widgets", "tab": "", "label": "Transient decay", "keywords": "audio visualizer spectrum profile dynamics transient decay", "fallback": ""},
    {"id": "visualizer-audioremap", "section": "widgets", "tab": "", "label": "Frequency remapping exponent", "keywords": "audio visualizer spectrum profile dynamics frequency remapping exponent", "fallback": ""},

    {"id": "visualizer-contourbackend", "section": "widgets", "tab": "", "label": "Contour renderer", "keywords": "audio visualizer spectrum perimeter contour contour renderer", "fallback": ""},
    {"id": "visualizer-contourinnerreach", "section": "widgets", "tab": "", "label": "Inner line reach", "keywords": "audio visualizer spectrum perimeter contour inner line reach", "fallback": ""},
    {"id": "visualizer-contourfillopacity", "section": "widgets", "tab": "", "label": "Ribbon fill opacity", "keywords": "audio visualizer spectrum perimeter contour ribbon fill opacity", "fallback": ""},
    {"id": "visualizer-contourhalostrength", "section": "widgets", "tab": "", "label": "Contour halo intensity", "keywords": "audio visualizer spectrum perimeter contour contour halo intensity", "fallback": ""},
    {"id": "visualizer-contourhalowidth", "section": "widgets", "tab": "", "label": "Contour halo width", "keywords": "audio visualizer spectrum perimeter contour contour halo width", "fallback": ""},
    {"id": "visualizer-contourcolormix", "section": "widgets", "tab": "", "label": "Contour accent blend", "keywords": "audio visualizer spectrum perimeter contour contour accent blend", "fallback": ""},
    {"id": "visualizer-contourfloor", "section": "widgets", "tab": "", "label": "Contour minimum displacement", "keywords": "audio visualizer spectrum perimeter contour contour minimum displacement", "fallback": ""},
    {"id": "visualizer-contourrate", "section": "widgets", "tab": "", "label": "Contour update limit", "keywords": "audio visualizer spectrum contour frame rate performance", "fallback": ""},
    {"id": "visualizer-composition", "section": "widgets", "tab": "", "label": "Perimeter composition", "keywords": "audio visualizer spectrum perimeter contour continuous orbit perimeter composition", "fallback": ""},
    {"id": "visualizer-contourstyle", "section": "widgets", "tab": "", "label": "Contour style", "keywords": "audio visualizer spectrum perimeter contour continuous orbit contour style", "fallback": ""},
    {"id": "visualizer-contourcolor", "section": "widgets", "tab": "", "label": "Contour ink", "keywords": "audio visualizer spectrum perimeter contour continuous orbit contour ink", "fallback": ""},
    {"id": "visualizer-contourmapping", "section": "widgets", "tab": "", "label": "Contour frequency mapping", "keywords": "audio visualizer spectrum perimeter contour continuous orbit contour frequency mapping", "fallback": ""},
    {"id": "visualizer-contourradius", "section": "widgets", "tab": "", "label": "Contour corner radius", "keywords": "audio visualizer spectrum perimeter contour continuous orbit contour corner radius", "fallback": ""},
    {"id": "visualizer-contourdepth", "section": "widgets", "tab": "", "label": "Contour reach", "keywords": "audio visualizer spectrum perimeter contour continuous orbit contour reach", "fallback": ""},
    {"id": "visualizer-contourwidth", "section": "widgets", "tab": "", "label": "Contour line width", "keywords": "audio visualizer spectrum perimeter contour continuous orbit contour line width", "fallback": ""},
    {"id": "visualizer-contouropacity", "section": "widgets", "tab": "", "label": "Contour opacity", "keywords": "audio visualizer spectrum perimeter contour continuous orbit contour opacity", "fallback": ""},
    {"id": "visualizer-contourdetail", "section": "widgets", "tab": "", "label": "Contour sample budget", "keywords": "audio visualizer spectrum perimeter contour continuous orbit contour sample budget", "fallback": ""},
    {"id": "visualizer-contourphase", "section": "widgets", "tab": "", "label": "Contour frequency phase", "keywords": "audio visualizer spectrum perimeter contour continuous orbit contour frequency phase", "fallback": ""},
    {"id": "visualizer-contoursmoothing", "section": "widgets", "tab": "", "label": "Contour frequency smoothing", "keywords": "audio visualizer spectrum perimeter contour continuous orbit contour frequency smoothing", "fallback": ""},
    {"id": "visualizer-studio", "section": "widgets", "tab": "", "label": "Visualizer studio", "keywords": "audio visualizer spectrum draft edit preview undo apply", "fallback": ""},
    {"id": "visualizer-studiomonitor", "section": "widgets", "tab": "", "label": "Monitor connector", "keywords": "audio visualizer spectrum monitor display per screen overrides", "fallback": ""},
    {"id": "visualizer-studioedge", "section": "widgets", "tab": "", "label": "Edge override target", "keywords": "audio visualizer spectrum edge top bottom left right override inherit", "fallback": ""},
    {"id": "visualizer-studiopresets", "section": "widgets", "tab": "", "label": "Visualizer presets", "keywords": "audio visualizer spectrum named save load preset library", "fallback": ""},
    {"id": "visualizer-studioimport", "section": "widgets", "tab": "", "label": "Import visualizer preset", "keywords": "audio visualizer spectrum export import JSON copy share", "fallback": ""},

    {"id": "visualizer-artworkshellaccent", "section": "widgets", "tab": "", "label": "Temporary shell accent", "keywords": "audio visualizer spotify album cover adaptive theme colors island dock temporary", "fallback": ""},
    {"id": "visualizer-artworkmix", "section": "widgets", "tab": "", "label": "Artwork color blend", "keywords": "audio visualizer spotify album cover color strength palette", "fallback": ""},
    {"id": "visualizer-artworkvividness", "section": "widgets", "tab": "", "label": "Artwork vividness", "keywords": "audio visualizer spotify album cover color saturation palette", "fallback": ""},
    {"id": "visualizer-artworktint", "section": "widgets", "tab": "", "label": "Wallpaper palette tint", "keywords": "audio visualizer spotify album cover wallpaper overlay tint", "fallback": ""},
    {"id": "visualizer-artworkpulse", "section": "widgets", "tab": "", "label": "Wallpaper audio pulse", "keywords": "audio visualizer spotify album cover wallpaper bass brightness reactive", "fallback": ""},
    {"id": "visualizer-artworkmediaaccent", "section": "widgets", "tab": "", "label": "Spotify seek bar accent", "keywords": "audio visualizer spotify media player progress color palette", "fallback": ""},
    {"id": "visualizer-glowstrength", "section": "widgets", "tab": "", "label": "Glow intensity", "keywords": "audio visualizer spectrum effects halo luminous bloom shadow", "fallback": ""},
    {"id": "visualizer-glowradius", "section": "widgets", "tab": "", "label": "Glow radius", "keywords": "audio visualizer spectrum effects halo blur radius soft", "fallback": ""},
    {"id": "visualizer-glowcolor", "section": "widgets", "tab": "", "label": "Glow color", "keywords": "audio visualizer spectrum effects halo tint primary secondary", "fallback": ""},
    {"id": "visualizer-glowquality", "section": "widgets", "tab": "", "label": "Glow resolution", "keywords": "audio visualizer spectrum effects halo texture resolution quality performance", "fallback": ""},
    {"id": "visualizer-trailstrength", "section": "widgets", "tab": "", "label": "Peak afterimage", "keywords": "audio visualizer spectrum effects trail decay history echo peak", "fallback": ""},
    {"id": "visualizer-reflectionstrength", "section": "widgets", "tab": "", "label": "Reflection opacity", "keywords": "audio visualizer spectrum effects mirror reflection opacity", "fallback": ""},
    {"id": "visualizer-reflectiondepth", "section": "widgets", "tab": "", "label": "Reflection depth", "keywords": "audio visualizer spectrum effects mirror reflection size", "fallback": ""},
    {"id": "visualizer-ribbonstrength", "section": "widgets", "tab": "", "label": "Ribbon opacity", "keywords": "audio visualizer spectrum effects wave ribbon overlay", "fallback": ""},
    {"id": "visualizer-ribbonscale", "section": "widgets", "tab": "", "label": "Ribbon reach", "keywords": "audio visualizer spectrum effects wave ribbon height amplitude", "fallback": ""},
    {"id": "visualizer-ribboncolor", "section": "widgets", "tab": "", "label": "Ribbon color", "keywords": "audio visualizer spectrum effects wave ribbon tint primary secondary", "fallback": ""},
    {"id": "visualizer-renderrate", "section": "widgets", "tab": "", "label": "Spectrum update rate", "keywords": "audio visualizer spectrum refresh fps performance", "fallback": ""},
    {"id": "visualizer-interpolation", "section": "widgets", "tab": "", "label": "Frame interpolation", "keywords": "audio visualizer spectrum smooth animation direct linear", "fallback": ""},
    {"id": "visualizer-blendtime", "section": "widgets", "tab": "", "label": "Frame blend time", "keywords": "audio visualizer spectrum latency transition duration", "fallback": ""},
    {"id": "visualizer-amplitudecurve", "section": "widgets", "tab": "", "label": "Amplitude exponent", "keywords": "audio visualizer spectrum power height curve response", "fallback": ""},
    {"id": "visualizer-baseink", "section": "widgets", "tab": "", "label": "Base intensity", "keywords": "audio visualizer spectrum shader opacity brightness base", "fallback": ""},
    {"id": "visualizer-tipink", "section": "widgets", "tab": "", "label": "Fade tip intensity", "keywords": "audio visualizer spectrum shader gradient alpha opacity", "fallback": ""},
    {"id": "visualizer-enabled", "section": "widgets", "tab": "", "label": "Perimeter visualizer", "keywords": "audio visualizer spectrum perimeter enable", "fallback": ""},
    {"id": "visualizer-top", "section": "widgets", "tab": "", "label": "Top edge", "keywords": "audio visualizer spectrum placement", "fallback": ""},
    {"id": "visualizer-bottom", "section": "widgets", "tab": "", "label": "Bottom edge", "keywords": "audio visualizer spectrum placement", "fallback": ""},
    {"id": "visualizer-left", "section": "widgets", "tab": "", "label": "Left edge", "keywords": "audio visualizer spectrum placement", "fallback": ""},
    {"id": "visualizer-right", "section": "widgets", "tab": "", "label": "Right edge", "keywords": "audio visualizer spectrum placement", "fallback": ""},
    {"id": "visualizer-scope", "section": "widgets", "tab": "", "label": "Monitor scope", "keywords": "audio visualizer spectrum monitor display", "fallback": ""},
    {"id": "visualizer-depth", "section": "widgets", "tab": "", "label": "Amplitude height", "keywords": "audio visualizer spectrum height size", "fallback": ""},
    {"id": "visualizer-inset", "section": "widgets", "tab": "", "label": "Screen inset", "keywords": "audio visualizer spectrum margin offset", "fallback": ""},
    {"id": "visualizer-bar", "section": "widgets", "tab": "", "label": "Bar width", "keywords": "audio visualizer spectrum density thickness", "fallback": ""},
    {"id": "visualizer-gap", "section": "widgets", "tab": "", "label": "Bar spacing", "keywords": "audio visualizer spectrum density gap", "fallback": ""},
    {"id": "visualizer-floor", "section": "widgets", "tab": "", "label": "Minimum bar height", "keywords": "audio visualizer spectrum floor idle", "fallback": ""},
    {"id": "visualizer-opacity", "section": "widgets", "tab": "", "label": "Visualizer opacity", "keywords": "audio visualizer spectrum transparency", "fallback": ""},
    {"id": "visualizer-style", "section": "widgets", "tab": "", "label": "Spectrum style", "keywords": "audio visualizer spectrum style shape", "fallback": ""},
    {"id": "visualizer-fill", "section": "widgets", "tab": "", "label": "Spectrum fill", "keywords": "audio visualizer spectrum gradient", "fallback": ""},
    {"id": "visualizer-palette", "section": "widgets", "tab": "", "label": "Spectrum palette", "keywords": "audio visualizer spectrum color colour palette Spotify artwork album cover", "fallback": ""},
    {"id": "visualizer-mapping", "section": "widgets", "tab": "", "label": "Frequency layout", "keywords": "audio visualizer spectrum frequency distribution", "fallback": ""},
    {"id": "visualizer-reverse", "section": "widgets", "tab": "", "label": "Reverse bands", "keywords": "audio visualizer spectrum frequency orientation", "fallback": ""},
    {"id": "visualizer-peaks", "section": "widgets", "tab": "", "label": "Peak markers", "keywords": "audio visualizer spectrum peak caps", "fallback": ""},
    {"id": "visualizer-hidesilence", "section": "widgets", "tab": "", "label": "Hide in silence", "keywords": "audio visualizer spectrum silence idle", "fallback": ""},
    {"id": "visualizer-gain", "section": "widgets", "tab": "", "label": "Sensitivity", "keywords": "audio visualizer spectrum gain amplitude", "fallback": ""},
    {"id": "visualizer-bass", "section": "widgets", "tab": "", "label": "Bass emphasis", "keywords": "audio visualizer spectrum low frequency", "fallback": ""},
    {"id": "visualizer-mid", "section": "widgets", "tab": "", "label": "Midrange emphasis", "keywords": "audio visualizer spectrum middle frequency", "fallback": ""},
    {"id": "visualizer-treble", "section": "widgets", "tab": "", "label": "Treble emphasis", "keywords": "audio visualizer spectrum high frequency", "fallback": ""},
    {"id": "visualizer-gate", "section": "widgets", "tab": "", "label": "Noise gate", "keywords": "audio visualizer spectrum silence threshold", "fallback": ""},
    {"id": "visualizer-attack", "section": "widgets", "tab": "", "label": "Attack time", "keywords": "audio visualizer spectrum response rise smoothing", "fallback": ""},
    {"id": "visualizer-release", "section": "widgets", "tab": "", "label": "Release time", "keywords": "audio visualizer spectrum response fall smoothing", "fallback": ""},
    {"id": "visualizer-peakdecay", "section": "widgets", "tab": "", "label": "Peak decay", "keywords": "audio visualizer spectrum response decay", "fallback": ""},

    {
        "id": "music-wallpaper",
        "section": "appearance",
        "tab": "wallpaper",
        "label": "Spotify artwork",
        "keywords": "spotify music album cover artwork background enable",
        "fallback": ""
    },
    {
        "id": "music-blur",
        "section": "appearance",
        "tab": "wallpaper",
        "label": "Blur",
        "keywords": "spotify music wallpaper gaussian softness",
        "fallback": "music-wallpaper"
    },
    {
        "id": "music-saturation",
        "section": "appearance",
        "tab": "wallpaper",
        "label": "Saturation",
        "keywords": "spotify music wallpaper color colour vibrance",
        "fallback": "music-wallpaper"
    },
    {
        "id": "music-brightness",
        "section": "appearance",
        "tab": "wallpaper",
        "label": "Brightness",
        "keywords": "spotify music wallpaper exposure dark dim",
        "fallback": "music-wallpaper"
    },
    {
        "id": "music-zoom",
        "section": "appearance",
        "tab": "wallpaper",
        "label": "Artwork zoom",
        "keywords": "spotify music wallpaper scale crop",
        "fallback": "music-wallpaper"
    },
    {
        "id": "music-quality",
        "section": "appearance",
        "tab": "wallpaper",
        "label": "Render quality",
        "keywords": "spotify music wallpaper gpu balanced full resolution",
        "fallback": "music-wallpaper"
    },
    {
        "id": "music-transition",
        "section": "appearance",
        "tab": "wallpaper",
        "label": "Transition duration",
        "keywords": "spotify music wallpaper crossfade animation speed",
        "fallback": "music-wallpaper"
    },
    {
        "id": "shell-rounding",
        "section": "appearance",
        "tab": "type",
        "label": "Corner rounding",
        "keywords": "visual language caelestia radius corners",
        "fallback": ""
    },
    {
        "id": "shell-spacing",
        "section": "appearance",
        "tab": "type",
        "label": "Spacing",
        "keywords": "visual language caelestia gap density",
        "fallback": ""
    },
    {
        "id": "shell-padding",
        "section": "appearance",
        "tab": "type",
        "label": "Padding",
        "keywords": "visual language caelestia inset margins",
        "fallback": ""
    },
    {
        "id": "shell-type-size",
        "section": "appearance",
        "tab": "type",
        "label": "Type size",
        "keywords": "visual language caelestia typography font scale",
        "fallback": ""
    },
    {
        "id": "shell-reference-scale",
        "section": "appearance",
        "tab": "type",
        "label": "Reference scale",
        "keywords": "visual language reset default proportions",
        "fallback": ""
    },
    {"id": "shell-motion-role", "section": "appearance", "tab": "motion", "label": "Animation role", "keywords": "semantic motion animation geometry feedback workspace selection", "fallback": ""},
    {"id": "shell-motion-role-speed", "section": "appearance", "tab": "motion", "label": "Role duration multiplier", "keywords": "semantic motion animation pace speed timing", "fallback": ""},
    {"id": "shell-motion-role-curve", "section": "appearance", "tab": "motion", "label": "Role easing curve", "keywords": "semantic motion bezier easing animation curve", "fallback": ""},
    {
        "id": "shell-motion-duration",
        "section": "appearance",
        "tab": "motion",
        "label": "Motion duration",
        "keywords": "caelestia animation speed duration reduced motion",
        "fallback": ""
    },
    {
        "id": "shell-motion-preset",
        "section": "appearance",
        "tab": "motion",
        "label": "Pace",
        "keywords": "caelestia easing animation curve preset",
        "fallback": ""
    },
    {
        "id": "shell-game-mode",
        "section": "appearance",
        "tab": "motion",
        "label": "Game mode",
        "keywords": "performance reduced motion animation",
        "fallback": ""
    },
    {
        "id": "workspace-groups",
        "section": "bar",
        "tab": "workspaces",
        "label": "Fixed workspace groups",
        "keywords": "bar fixed slots desktops",
        "fallback": ""
    },
    {
        "id": "workspace-sliding",
        "section": "bar",
        "tab": "workspaces",
        "label": "Sliding dot indicator",
        "keywords": "bar active pill animation dots",
        "fallback": ""
    },
    {
        "id": "workspace-trail",
        "section": "bar",
        "tab": "workspaces",
        "label": "Workspace indicator trail",
        "keywords": "bar trailing stretch animation caelestia",
        "fallback": ""
    },
    {
        "id": "workspace-wheel",
        "section": "bar",
        "tab": "workspaces",
        "label": "Scroll to switch workspaces",
        "keywords": "bar touchpad wheel navigation",
        "fallback": ""
    },
    {
        "id": "workspace-apps",
        "section": "bar",
        "tab": "workspaces",
        "label": "Applications",
        "keywords": "bar workspace window icons occupied",
        "fallback": ""
    },
    {
        "id": "workspace-numbers",
        "section": "bar",
        "tab": "workspaces",
        "label": "Numbers while Super is held",
        "keywords": "bar workspace keyboard numbers",
        "fallback": ""
    },
    {
        "id": "workspace-count",
        "section": "bar",
        "tab": "workspaces",
        "label": "Workspaces shown",
        "keywords": "bar desktop slots number",
        "fallback": ""
    },
    {
        "id": "workspace-maximum",
        "section": "bar",
        "tab": "workspaces",
        "label": "Workspaces available",
        "keywords": "bar desktop maximum number",
        "fallback": ""
    },
    {
        "id": "launcher-order",
        "section": "launcher",
        "tab": "results",
        "label": "Order",
        "keywords": "apps alphabetic recent frequency ranking",
        "fallback": ""
    },
    {
        "id": "launcher-super-tap",
        "section": "launcher",
        "tab": "results",
        "label": "Tap Super",
        "keywords": "apps keyboard alone shortcut",
        "fallback": ""
    },
    {
        "id": "launcher-results",
        "section": "launcher",
        "tab": "results",
        "label": "Results shown",
        "keywords": "apps list rows height",
        "fallback": ""
    },
    {
        "id": "launcher-fit",
        "section": "launcher",
        "tab": "results",
        "label": "As tall as the answer",
        "keywords": "apps list size fit height",
        "fallback": ""
    },
    {
        "id": "launcher-scrollbar",
        "section": "launcher",
        "tab": "results",
        "label": "Always show scrollbar",
        "keywords": "apps list scroll rail mouse",
        "fallback": ""
    },
    {
        "id": "launcher-action-prefix",
        "section": "launcher",
        "tab": "results",
        "label": "Caelestia action prefix (/)",
        "keywords": "apps slash command actions",
        "fallback": ""
    },
    {
        "id": "launcher-filters",
        "section": "launcher",
        "tab": "results",
        "label": "Caelestia application filters (@)",
        "keywords": "apps metadata qualifiers categories search",
        "fallback": ""
    },
    {
        "id": "bar-style",
        "section": "bar",
        "tab": "style",
        "label": "Style",
        "keywords": "grouped spread island bezel docked",
        "fallback": ""
    },
    {
        "id": "bar-height",
        "section": "bar",
        "tab": "style",
        "label": "Bar height",
        "keywords": "size thickness",
        "fallback": ""
    },
    {
        "id": "bar-top-margin",
        "section": "bar",
        "tab": "style",
        "label": "Top margin",
        "keywords": "position spacing",
        "fallback": ""
    },
    {
        "id": "bar-side-margin",
        "section": "bar",
        "tab": "style",
        "label": "Side margin",
        "keywords": "position spacing",
        "fallback": ""
    },
    {
        "id": "bar-shadow",
        "section": "bar",
        "tab": "style",
        "label": "Shadow",
        "keywords": "depth gpu",
        "fallback": ""
    },
    {
        "id": "island-position",
        "section": "island",
        "tab": "island",
        "label": "Position",
        "keywords": "floating notch docked attached",
        "fallback": ""
    },
    {
        "id": "island-hover",
        "section": "island",
        "tab": "island",
        "label": "A glance on hover",
        "keywords": "summary pointer",
        "fallback": ""
    },
    {
        "id": "island-music",
        "section": "island",
        "tab": "island",
        "label": "Music on the resting island",
        "keywords": "spectrum spotify",
        "fallback": ""
    },
    {
        "id": "island-clock",
        "section": "island",
        "tab": "island",
        "label": "Clock format",
        "keywords": "time date",
        "fallback": ""
    },
    {
        "id": "island-seconds",
        "section": "island",
        "tab": "island",
        "label": "Show seconds",
        "keywords": "clock performance",
        "fallback": ""
    },
    {
        "id": "notification-timeout",
        "section": "island",
        "tab": "notifications",
        "label": "How long one stays",
        "keywords": "notification toast duration",
        "fallback": ""
    },
    {
        "id": "notification-dnd",
        "section": "island",
        "tab": "notifications",
        "label": "Do not disturb",
        "keywords": "mute silence notification",
        "fallback": ""
    },
    {
        "id": "osd-style",
        "section": "island",
        "tab": "notifications",
        "label": "Shown",
        "keywords": "osd notification island volume brightness",
        "fallback": ""
    },
    {
        "id": "dock-enabled",
        "section": "dock",
        "tab": "",
        "label": "Show the dock",
        "keywords": "dock enable",
        "fallback": ""
    },
    {
        "id": "dock-edge",
        "section": "dock",
        "tab": "",
        "label": "Edge",
        "keywords": "position bottom left right",
        "fallback": ""
    },
    {
        "id": "dock-alignment",
        "section": "dock",
        "tab": "",
        "label": "Alignment",
        "keywords": "position start center end",
        "fallback": ""
    },
    {
        "id": "dock-icon-size",
        "section": "dock",
        "tab": "",
        "label": "Icon size",
        "keywords": "scale",
        "fallback": ""
    },
    {
        "id": "dock-magnify",
        "section": "dock",
        "tab": "",
        "label": "Magnify on hover",
        "keywords": "motion pointer",
        "fallback": ""
    },
    {
        "id": "dock-launcher",
        "section": "dock",
        "tab": "",
        "label": "Launcher button",
        "keywords": "applications",
        "fallback": ""
    },
    {
        "id": "dock-autohide",
        "section": "dock",
        "tab": "",
        "label": "Hide until pointed at",
        "keywords": "autohide hover",
        "fallback": ""
    },
    {
        "id": "window-rounding",
        "section": "windows",
        "tab": "",
        "label": "Window rounding",
        "keywords": "corners radius",
        "fallback": ""
    },
    {
        "id": "window-gap-inner",
        "section": "windows",
        "tab": "",
        "label": "Inner gap",
        "keywords": "spacing tiling",
        "fallback": ""
    },
    {
        "id": "window-gap-outer",
        "section": "windows",
        "tab": "",
        "label": "Outer gap",
        "keywords": "spacing tiling",
        "fallback": ""
    },
    {
        "id": "window-opacity",
        "section": "windows",
        "tab": "",
        "label": "Inactive opacity",
        "keywords": "transparency",
        "fallback": ""
    },
    {
        "id": "window-blur",
        "section": "windows",
        "tab": "",
        "label": "Blur",
        "keywords": "glass compositor",
        "fallback": ""
    },
    {
        "id": "window-animation",
        "section": "windows",
        "tab": "",
        "label": "Preset",
        "keywords": "hyprland window animation easing",
        "fallback": ""
    },
    {
        "id": "keyboard-repeat",
        "section": "input",
        "tab": "keyboard",
        "label": "Key repeat rate",
        "keywords": "typing speed",
        "fallback": ""
    },
    {
        "id": "keyboard-osk",
        "section": "input",
        "tab": "keyboard",
        "label": "On-screen keyboard",
        "keywords": "touch",
        "fallback": ""
    },
    {
        "id": "pointer-sensitivity",
        "section": "input",
        "tab": "pointer",
        "label": "Sensitivity",
        "keywords": "mouse speed",
        "fallback": ""
    },
    {
        "id": "pointer-size",
        "section": "input",
        "tab": "pointer",
        "label": "Cursor size",
        "keywords": "mouse scale",
        "fallback": ""
    },
    {
        "id": "controls-volume",
        "section": "controls",
        "tab": "",
        "label": "Volume above 100 %",
        "keywords": "sound audio amplification",
        "fallback": ""
    },
    {
        "id": "controls-size",
        "section": "controls",
        "tab": "",
        "label": "Size",
        "keywords": "grid dimensions",
        "fallback": ""
    },
    {
        "id": "launcher-universal-limit",
        "section": "launcher",
        "tab": "results",
        "label": "Universal results per source",
        "keywords": "search catalogue consult fuzzy group density",
        "fallback": ""
    },
    {
        "id": "launcher-preview-mode",
        "section": "launcher", "tab": "results", "label": "Show previews",
        "keywords": "inspector marginalia result details preview", "fallback": ""
    },
    {
        "id": "launcher-preview-width",
        "section": "launcher", "tab": "results", "label": "Expanded width",
        "keywords": "inspector preview width launcher layout", "fallback": ""
    },
    {
        "id": "launcher-annotations",
        "section": "launcher", "tab": "results", "label": "Result annotations",
        "keywords": "metadata marginalia result labels", "fallback": ""
    },
    {
        "id": "launcher-width", "section": "launcher", "tab": "results", "label": "Application launcher width",
        "keywords": "launcher size geometry caelestia proportions", "fallback": ""
    },
    {
        "id": "launcher-density", "section": "launcher", "tab": "results", "label": "Result density",
        "keywords": "compact comfortable normal row icon spacing", "fallback": ""
    },
    {
        "id": "launcher-keep-recent", "section": "launcher", "tab": "results", "label": "Remember recent public actions",
        "keywords": "history privacy persistence recent commands", "fallback": ""
    },
    {
        "id": "desktop-spectrum",
        "section": "widgets",
        "tab": "",
        "label": "Spectrum",
        "keywords": "audio music visualizer desktop edge spectrum cava bars perimeter",
        "fallback": ""
    },
    {
        "id": "desktop-notes",
        "section": "widgets",
        "tab": "",
        "label": "Notes on the edges",
        "keywords": "deck",
        "fallback": ""
    },
    {
        "id": "mediaPanelArtwork",
        "section": "modules",
        "tab": "",
        "label": "Show artwork",
        "keywords": "media player album art cover picture",
        "fallback": ""
    },
    {
        "id": "mediaPanelLyrics",
        "section": "modules",
        "tab": "",
        "label": "Show lyrics in player",
        "keywords": "media player song lyrics karaoke text",
        "fallback": ""
    },
    {
        "id": "mediaPanelSpin",
        "section": "modules",
        "tab": "",
        "label": "Rotate circular artwork",
        "keywords": "media player spin animation album cover",
        "fallback": ""
    },
    {
        "id": "mediaPanelAccent",
        "section": "modules",
        "tab": "",
        "label": "Artwork accent",
        "keywords": "media player color artwork palette",
        "fallback": ""
    },
    {
        "id": "mediaPanelExtras",
        "section": "modules",
        "tab": "",
        "label": "Show extra media actions",
        "keywords": "media player spotify favourite wallpaper buttons",
        "fallback": ""
    },
    {
        "id": "mediaPanelRemaining",
        "section": "modules",
        "tab": "",
        "label": "Show remaining time",
        "keywords": "media player duration time countdown",
        "fallback": ""
    },
    {
        "id": "mediaPanelSeekStep",
        "section": "modules",
        "tab": "",
        "label": "Keyboard seek step",
        "keywords": "media player seek scrub playback seconds",
        "fallback": ""
    },
    {
        "id": "module-cover",
        "section": "modules",
        "tab": "",
        "label": "Shape",
        "keywords": "media album cover",
        "fallback": ""
    },
    {
        "id": "display-scale",
        "section": "monitors",
        "tab": "screen",
        "label": "Scale",
        "keywords": "monitor dpi fractional",
        "fallback": ""
    },
    {
        "id": "display-refresh",
        "section": "monitors",
        "tab": "screen",
        "label": "Refresh rate",
        "keywords": "hz frequency",
        "fallback": ""
    },
    {
        "id": "display-vrr",
        "section": "monitors",
        "tab": "screen",
        "label": "Variable refresh",
        "keywords": "adaptive sync",
        "fallback": ""
    },
    {
        "id": "idle-lock",
        "section": "session",
        "tab": "idle",
        "label": "Lock after",
        "keywords": "timeout",
        "fallback": ""
    },
    {
        "id": "idle-screen",
        "section": "session",
        "tab": "idle",
        "label": "Screen off after",
        "keywords": "timeout display",
        "fallback": ""
    },
    {
        "id": "idle-suspend",
        "section": "session",
        "tab": "idle",
        "label": "Suspend after",
        "keywords": "sleep timeout",
        "fallback": ""
    },
    {
        "id": "system-language",
        "section": "system",
        "tab": "machine",
        "label": "Language",
        "keywords": "locale translation",
        "fallback": ""
    },
    {
        "id": "module-weather",
        "section": "modules",
        "tab": "",
        "label": "Location",
        "keywords": "weather city postcode airport",
        "fallback": ""
    }
];

// Score complete token matches first, then label prefixes/substring matches.
// All query words must match somewhere; punctuation in shortcuts is preserved.
function tokens(value) {
    return String(value || "").toLowerCase().trim().split(/\s+/).filter(Boolean);
}

function score(entry, query) {
    const words = tokens(query);
    if (!words.length) return -1;
    const label = String(entry.label || "").toLowerCase();
    const original = String(entry.original || "").toLowerCase();
    const path = String(entry.path || "").toLowerCase();
    const extra = String(entry.keywords || "").toLowerCase();
    const fields = [label, original, path, extra];
    let points = 0;
    for (const word of words) {
        if (!fields.some(field => field.includes(word))) return -1;
        points += label === word || original === word ? 30
            : tokens(label).some(part => part.startsWith(word)) || tokens(original).some(part => part.startsWith(word)) ? 15
            : label.includes(word) || original.includes(word) ? 9
            : path.includes(word) ? 4 : 1;
    }
    if (label === words.join(" ") || original === words.join(" ")) points += 60;
    if (entry.anchor) points += 3;
    return points;
}

function find(sections, query, translate) {
    if (!tokens(query).length) return [];
    const rows = [];
    for (const target of targets) {
        const section = sections.find(row => row.id === target.section);
        const tab = section?.tabs.find(row => row.id === target.tab);
        if (!section || (target.tab && !tab)) continue;
        rows.push({id: target.id, section: section.id, tab: tab?.id || "", label: translate(target.label),
            original: target.label, path: section.label + (tab ? " / " + tab.label : ""),
            keywords: target.keywords, icon: section.icon, anchor: target.id, fallback: target.fallback});
    }
    for (const section of sections) {
        rows.push({id: "page:"+section.id, section: section.id, tab: "", label: section.label,
            path: "", keywords: section.keywords+" "+section.blurb, icon: section.icon});
        for (const tab of section.tabs)
            rows.push({id: "page:"+section.id+"/"+tab.id, section: section.id, tab: tab.id,
                label: tab.label, path: section.label, keywords: "", icon: section.icon});
    }
    return rows.map((row, order) => ({row, order, score: score(row, query)}))
        .filter(item => item.score >= 0)
        .sort((a,b) => b.score-a.score || a.order-b.order).map(item => item.row);
}

function select(rows, previous) {
    return rows.some(row => row.id === previous) ? previous : rows[0]?.id || "";
}

function step(rows, previous, delta) {
    if (!rows.length) return "";
    const index = rows.findIndex(row => row.id === previous);
    if (index < 0) return rows[delta < 0 ? rows.length-1 : 0].id;
    return rows[((index+delta)%rows.length+rows.length)%rows.length].id;
}

function destination(id) {
    return targets.find(row => row.id === id) || null;
}

// Hidden tabs and collapsed controls are never selected as reveal targets.
// Use the explicitly named fallback; never enable or mutate a setting to reveal it.
function anchor(item, id) {
    if (!item || !id || !item.visible) return null;
    if (item.objectName === "setting:"+id && item.width > 0 && item.height > 0) return item;
    for (const child of item.children || []) {
        const found = anchor(child, id);
        if (found) return found;
    }
    return null;
}

function focusable(item) {
    if (!item || !item.visible || !item.enabled || item.opacity === 0) return null;
    if (item.activeFocusOnTab && item.width > 0 && item.height > 0) return item;
    for (const child of item.children || []) {
        const found = focusable(child);
        if (found) return found;
    }
    return null;
}

// Scroll minimally, with a small breathing margin. Tall targets align at the top.
function revealOffset(current, viewport, content, top, height, margin) {
    const maximum = Math.max(0, content-viewport);
    if (![current,viewport,content,top,height,margin].every(Number.isFinite)) return 0;
    const inset = Math.min(Math.max(0,margin), Math.max(0,viewport/4));
    let next = current;
    if (height+2*inset > viewport || top-inset < current) next = top-inset;
    else if (top+height+inset > current+viewport) next = top+height+inset-viewport;
    return Math.max(0,Math.min(maximum,next));
}

// Launcher integration uses the very same control destinations and ranking.
// The path uses stable identifiers because the launcher doesn't own the
// Settings window's translated section model.
function launcherMatches(query, translate, browseAll) {
    if (!tokens(query).length && !browseAll) return [];
    return targets.map((target, index) => {
        const label = translate(target.label);
        const path = target.section + (target.tab ? " / " + target.tab : "");
        return {score: browseAll && !tokens(query).length ? 0 : score({label, original: target.label, path,
            keywords: target.keywords, anchor: target.id}, query), index,
            row: {kind: "setting", id: target.id, icon: "󰒓", name: label,
                subtitle: translate("Settings") + " · " + path, searchText: target.label + " " + target.keywords}};
    }).filter(item => item.score >= 0)
        .sort((a, b) => b.score - a.score || a.index - b.index).map(item => item.row);
}
