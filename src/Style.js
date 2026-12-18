// Type scale and 4px/8px spacing system scaled by theme.fontScale.

function fs(base) {
    var scale = (typeof theme !== "undefined" && theme.fontScale) ? theme.fontScale : 1.0;
    return Math.max(8, Math.round(base * scale));
}

function dp(base) {
    var scale = (typeof theme !== "undefined" && theme.fontScale) ? theme.fontScale : 1.0;
    return Math.round(base * scale);
}

function padXXS()   { return dp(2); }
function padXS()    { return dp(4); }
function padSM()    { return dp(8); }
function padMD()    { return dp(12); }
function padBase()  { return dp(16); }
function padLG()    { return dp(20); }
function padXL()    { return dp(24); }

function combineDateTime(existingExpr, fallbackDate, pickedDate, pickedTime) {
    var cur = (existingExpr || "").trim();
    var dateMatch = cur.match(/^(\d{4}-\d{2}-\d{2}|today|tomorrow)\b/i);
    var timeMatch = cur.match(/(\d{1,2}:\d{2}(?:\s*[ap]m)?)/i);
    var d = pickedDate !== undefined ? pickedDate : (dateMatch ? dateMatch[1] : (fallbackDate || ""));
    var t = pickedTime !== undefined ? pickedTime : (timeMatch ? timeMatch[1] : "09:00");
    if (t === "")
        return d;
    return d !== "" ? (d + " " + t) : t;
}

function priorityColor(prio, themeObj) {
    if (prio === "A") return themeObj.red;
    if (prio === "B") return themeObj.yellow;
    if (prio === "C") return themeObj.accent;
    if (prio === "D") return themeObj.green;
    if (prio !== "") return themeObj.muted;
    return "transparent";
}
