import QtQuick

Text {
    id: root
    property string iconName: ""
    property int iconSize: 18
    property bool filled: false

    readonly property bool hasSymbolFont: typeof materialSymbolFontFamily === "string" && materialSymbolFontFamily.length > 0

    function fallbackGlyph(name) {
        switch (name) {
        case "arrow_back": return "\u2190"
        case "arrow_forward": return "\u2192"
        case "chevron_left": return "\u2039"
        case "chevron_right": return "\u203A"
        case "keyboard_arrow_up": return "\u25B4"
        case "keyboard_arrow_down": return "\u25BE"
        case "add": return "+"
        case "close": return "\u00D7"
        case "star": return filled ? "\u2605" : "\u2606"
        case "search": return "\u2315"
        case "check_circle": return "\u2713"
        case "warning": return "!"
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
