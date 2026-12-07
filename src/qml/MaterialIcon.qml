pragma ComponentBehavior: Bound

import QtQuick

Text {
    id: root
    property string iconName: ""
    property int iconSize: 18
    property bool filled: false

    readonly property bool hasSymbolFont: typeof materialSymbolFontFamily === "string" && materialSymbolFontFamily.length > 0

    function fallbackGlyph(name: string): string {
        switch (name) {
        case "arrow_back": return "\u2190"
        case "arrow_forward": return "\u2192"
        case "chevron_left": return "\u2039"
        case "chevron_right": return "\u203A"
        case "keyboard_arrow_up": return "\u25B4"
        case "keyboard_arrow_down": return "\u25BE"
        case "add": return "+"
        case "remove": return "\u2212"
        case "close": return "\u00D7"
        case "star": return filled ? "\u2605" : "\u2606"
        case "search": return "\u2315"
        case "manage_search": return "\u2315"
        case "check":
        case "check_circle": return "\u2713"
        case "warning": return "!"
        case "sort": return "\u21C5"
        case "tune": return "\u2699"
        case "link": return "\u26D3"
        case "sync": return "\u21BB"
        case "cloud_done": return "\u2601"
        case "cloud_off": return "\u2601"
        case "cloud_queue": return "\u2601"
        case "cloud_sync": return "\u2601"
        case "help": return "?"
        case "fullscreen": return "\u26F6"
        case "fullscreen_exit": return "\u26F6"
        case "dock_to_right": return "\u25EB"
        case "filter_none": return "\u29C9"
        case "layers": return "\u2261"
        case "grid_view": return "\u25A6"
        case "photo":
        case "image":
        case "photo_library":
        case "add_photo_alternate":
        case "photo_album": return "\u25A3"
        case "delete":
        case "delete_outline":
        case "restore_from_trash": return "\u232B"
        case "content_copy": return "\u2398"
        case "undo": return "\u21B6"
        case "edit": return "\u270E"
        case "label": return "\u25C7"
        case "person":
        case "person_outline":
        case "face": return "\u263A"
        case "menu_book":
        case "auto_stories": return "\u25AF"
        case "zoom_in": return "+"
        case "keyboard": return "\u2328"
        case "verified_user": return "\u2713"
        case "drag_indicator": return "\u22EE"
        case "view_column":
        case "swap_horiz": return "\u21C4"
        default: return "\u2022"
        }
    }

    text: hasSymbolFont ? iconName : fallbackGlyph(iconName)
    font.family: hasSymbolFont ? materialSymbolFontFamily : ""
    font.pixelSize: iconSize
    font.variableAxes: hasSymbolFont ? ({ "FILL": filled ? 1 : 0, "wght": 400, "opsz": 24 }) : ({})
    color: FolioTheme.onSurfaceVariant
    horizontalAlignment: Text.AlignHCenter
    verticalAlignment: Text.AlignVCenter
    renderType: Text.NativeRendering
}
