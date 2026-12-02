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
function padXXL()   { return dp(32); }
