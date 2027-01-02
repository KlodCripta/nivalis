// SPDX-License-Identifier: GPL-3.0-only
.pragma library
// Qt Quick adaptation of Klod Cripta's Snow.qss and Nordic.qss (nivalis-legacy)
// and FrozenForest.qss (frozen-forest-theme). Columns are kept in menu order.
var names = ["Midnight", "Nordic", "Snow", "Frozen Forest"]
//                        Midnight    Nordic     Snow       Frozen Forest
var colors = {
    canvas:              ["#0f192a", "#07111d", "#f5faff", "#0b1740"],
    panel:               ["#142238", "#132742", "#dcebfa", "#061f30"],
    brand:               ["#f7fbff", "#9fe7ff", "#174a80", "#82e1e7"],
    menu:                ["#16283e", "#132742", "#edf5ff", "#092d3a"],
    menuHover:           ["#2d4d70", "#2b4868", "#cfdfef", "#07566a"],
    bar:                 ["#1d3148", "#213754", "#e3eefa", "#092d3a"],
    tabActive:           ["#1c324b", "#356d9e", "#bbd7f5", "#136b89"],
    tabHover:            ["#263d55", "#2b4868", "#d2e4f7", "#07566a"],
    field:               ["#1d2e45", "#132742", "#ffffff", "#0b1740"],
    password:            ["#101e31", "#07111d", "#ffffff", "#0b1740"],
    border:              ["#344961", "#2b4868", "#a8c4de", "#55678b"],
    focus:               ["#6095bc", "#9fe7ff", "#2564c9", "#82e1e7"],
    divider:             ["#2b425b", "#2b4868", "#caddef", "#314b76"],
    button:              ["#20354d", "#213754", "#ffffff", "#07566a"],
    hover:               ["#304c69", "#2b4868", "#e4f0fc", "#136b89"],
    pressed:             ["#37658b", "#356d9e", "#bbd7f5", "#5736a7"],
    buttonText:          ["#e4f3ff", "#dceaf6", "#174a80", "#eaf3ff"],
    primary:             ["#71d9ff", "#1e5dd8", "#2564c9", "#1550b8"],
    primaryHover:        ["#a3e6ff", "#356d9e", "#3478d6", "#7445b8"],
    primaryText:         ["#0e263d", "#ffffff", "#ffffff", "#ffffff"],
    disabled:            ["#21344d", "#192f49", "#edf3fa", "#15304b"],
    disabledText:        ["#8ea6be", "#a9bcd2", "#526781", "#a7bfd4"],
    text:                ["#f7fbff", "#dceaf6", "#15375b", "#eaf3ff"],
    muted:               ["#b9cde0", "#b9cde0", "#435e7b", "#b6c8dd"],
    accent:              ["#71d9ff", "#9fe7ff", "#175a98", "#82e1e7"],
    link:                ["#c9e6ff", "#c9e6ff", "#215284", "#cbdbec"],
    linkHover:           ["#71d9ff", "#9fe7ff", "#154fc0", "#82e1e7"],
    linkPressed:         ["#ffcb78", "#ffcb78", "#7d3070", "#edbcff"],
    incoming:            ["#25364e", "#213754", "#ffffff", "#152d65"],
    outgoing:            ["#19599e", "#1e5dd8", "#2564c9", "#1550b8"],
    incomingBorder:      ["#344961", "#2b4868", "#caddef", "#55678b"],
    outgoingBorder:      ["#286bb6", "#356d9e", "#2058b0", "#5736a7"],
    body:                ["#f5f8ff", "#f0f5fc", "#203c59", "#f0f6ff"],
    timestamp:           ["#acbed7", "#a9bcd2", "#435e7b", "#cbdbec"],
    outgoingTime:        ["#d9efff", "#deebff", "#d7e9ff", "#e4edff"],
    status:              ["#122e36", "#2b4868", "#d6e9fa", "#092d3a"],
    statusText:          ["#83e9c6", "#9fe7ff", "#174a80", "#82e1e7"],
    warning:             ["#332b25", "#332b25", "#fff0d6", "#332b25"],
    warningText:         ["#ffe1aa", "#ffe1aa", "#754000", "#ffe1aa"],
    error:               ["#ffb9af", "#ffb9af", "#a11d2f", "#ffb9af"],
    offline:             ["#f1be74", "#f1be74", "#975418", "#f1be74"],
    green:               ["#6ae4b7", "#6ae4b7", "#08735b", "#6ae4b7"],
    violet:              ["#d9a7ff", "#d9a7ff", "#763694", "#d9a7ff"],
    orange:              ["#ffcb78", "#ffcb78", "#a04806", "#ffcb78"],
    rose:                ["#ffa0aa", "#ffa0aa", "#b01f46", "#ffa0aa"],
    indigo:              ["#9eb8ff", "#9eb8ff", "#444abc", "#9eb8ff"]
}
function value(theme, role) {
    return colors[role][Math.max(0, names.indexOf(theme))]
}
