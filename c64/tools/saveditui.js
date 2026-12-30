#!/usr/bin/env node
/*
 *  saveditui.js - the save disk editor's page (savedit/index.html) in a
 *  headless Chromium, used as a person would (make saveditui): a new
 *  disk; slot 3 from a test game (Sol's system) with fields, flags,
 *  modules, an escort, a fleet and the star changed through the page's
 *  inputs; a value out of range refused; written; slot 1 made and
 *  deleted.  The disk image read back (savefmt.js) must hold exactly
 *  what was typed, and the page must raise no error.
 *
 *  It writes the disk the page made (OUT.d81: tools/vicesavedit.py loads
 *  it in the game) and, if asked, a screenshot of the page.
 *
 *  usage: node tools/saveditui.js OUT.d81 [SHOT.png [GROUPS]]
 *  (from c64/; GROUPS: the editor's groups open in the shot, e.g. 6,7)
 */
"use strict";

var fs = require("fs");
var os = require("os");
var path = require("path");
var cp = require("child_process");

var dir = path.resolve(__dirname, "../savedit");
var out = path.resolve(process.argv[2]);
var shot = process.argv[3] ? path.resolve(process.argv[3]) : null;
var tmp = fs.mkdtempSync(path.join(os.tmpdir(), "saveditui"));

/* the test, run in the page after it loads */
function test() {
    var out = [], ok = true, st, F = window.SaveFmt;
    function check(c, what) {
        if (!c) {
            ok = false;
            out.push("FAIL: " + what);
        }
    }
    function q(s) {
        return Array.prototype.slice.call(document.querySelectorAll(s));
    }
    function inputFor(name) {
        var n = q("#editor-body .name").filter(function (e) {
            return e.textContent === name;
        })[0];
        if (!n)
            throw new Error("no field " + name);
        return n.nextSibling.querySelector("input, select, textarea");
    }
    function flagInput(name) {
        var n = q(".fname").filter(function (e) {
            return e.textContent === name;
        })[0];
        return n.nextSibling.querySelector("input");
    }
    function setv(inp, v) {
        if (inp.type === "checkbox") {
            inp.checked = v;
            inp.dispatchEvent(new Event("change", {bubbles: true}));
            return;
        }
        inp.value = v;
        inp.dispatchEvent(new Event(inp.tagName === "SELECT" ? "change"
                                    : "input", {bubbles: true}));
    }
    function slotButtons(i) {
        return q("#slot-table tr")[i + 1];
    }
    /* the worlds' table's rows (its inputs change on "change") */
    function worldRows() {
        var d = q("#editor-body details.group").filter(function (x) {
            return /^Worlds/.test(x.querySelector("summary").textContent);
        })[0];
        return Array.prototype.slice.call(
            d.querySelectorAll("table tr"), 1);
    }
    function setc(inp, v) {
        inp.value = v;
        inp.dispatchEvent(new Event("change", {bubbles: true}));
    }
    function worldButton(text) {
        return q("#editor-body button").filter(function (b) {
            return b.textContent.indexOf(text) === 0;
        })[0];
    }
    window.confirm = function () { return true; };
    window.alert = function (m) { out.push("alert: " + m); ok = false; };
    try {
        document.getElementById("new-disk").click();
        st = window.SAVEDIT_STATE;
        check(st.disk && st.disk.blocksFree() === 3160, "a blank disk");
        check(q("#slot-table tr").length === 7, "six slots listed");

        /* slot 3 from Sol's system */
        var r = slotButtons(2);
        r.querySelector("select").value = "sol";
        r.querySelectorAll("button")[1].click();
        check(st.slot === 2, "editing slot 3");
        q("#editor-body details").forEach(function (d) { d.open = true; });
        setv(inputFor("res_units"), "77777");
        setv(inputFor("captain_name"), "Tester");
        setv(inputFor("ship_name"), "Unit Test");
        setv(inputFor("crew_enlisted"), "321");
        setv(inputFor("elements[3] Noble Gas"), "12");
        setv(inputFor("module_slots[0]"), "13");
        setv(inputFor("module_cost[9] Ion-Bolt Gun"), "77");
        setv(flagInput("MAIDENS_ON_SHIP"), true);
        setv(flagInput("FOUND_PLUTO_SPATHI"), "3");
        setv(flagInput("SHOFIXTI_KIA"), true);
        /* an escort: the Spathi, crew 30, Fwiffo */
        var er = q("#editor-body table")[0];
        setv(inputFor("n_escorts"), "2");
        var cells = er.querySelectorAll("tr")[2].querySelectorAll(
            "select, input");
        setv(cells[0], "6");
        setv(cells[1], "30");
        setv(cells[2], "16");
        /* the Spathi's fleet an ally */
        var fleetRow = q("#editor-body table tr").filter(function (t) {
            return t.firstChild.textContent === "Spathi";
        })[0];
        setv(fleetRow.querySelectorAll("select")[0], "1");
        /* a value out of range: refused, then fixed */
        var fuel = inputFor("landers");
        setv(fuel, "300");
        check(fuel.classList.contains("invalid"), "300 landers refused");
        document.getElementById("write-slot").click();
        check(!st.disk.read("uqmsave.2"), "written with a bad value");
        setv(fuel, "4");
        /* the search finds Fwiffo's flag */
        var search = q(".flag-tools input[type=text]")[0];
        setv(search, "fwiffo");
        var shown = q(".fname").filter(function (e) { return !e.hidden; });
        check(shown.length >= 1 && shown.every(function (e) {
            return e.textContent === "FOUND_PLUTO_SPATHI" ||
                   e.nextSibling.nextSibling.textContent.toLowerCase()
                   .indexOf("fwiffo") >= 0;
        }), "the search shows Fwiffo's flags only");
        setv(search, "");
        /* the worlds: Sol's four; Mercury's minerals all taken, the
         * Moon's removed, one added (refused as Mercury again, then
         * Jupiter) */
        check(worldRows().length === 4, "Sol's four worlds listed");
        setc(worldRows()[0].querySelectorAll("input[type=text]")[0],
             "FFFF");
        worldRows()[1].querySelector("button").click();
        worldButton("Add a world").click();
        check(worldRows().length === 4 && worldRows()[3].querySelector(
              "select").classList.contains("invalid"),
              "Mercury twice refused");
        document.getElementById("write-slot").click();
        check(!st.disk.read("uqmsave.2"), "written with a world twice");
        setc(worldRows()[3].querySelector("input[type=number]"), "5");
        setc(worldRows()[3].querySelectorAll("input[type=text]")[2], "6");
        document.getElementById("write-slot").click();

        /* the disk holds what was typed */
        var f = st.disk.read("uqmsave.2"), s = F.parseSave(f), g = s.game;
        check(s.status === 0, "the save is good: " + F.STATUS[s.status]);
        check(s.prg === 4, "SOLARSYS to go on in");
        check(F.getPath(g, "res_units") === 77777, "RU");
        check(F.getText(g, "captain_name") === "Tester", "the captain");
        check(F.getText(g, "ship_name") === "Unit Test", "the ship");
        check(F.getPath(g, "crew_enlisted") === 321, "the crew");
        check(F.getPath(g, "landers") === 4, "the landers");
        check(F.getPath(g, "elements[3]") === 12, "noble gas");
        check(F.getPath(g, "module_slots[0]") === 13, "a module");
        check(F.getPath(g, "module_cost[9]") === 77, "a price");
        var fl = F.flag("MAIDENS_ON_SHIP"), fp = F.flag("FOUND_PLUTO_SPATHI"),
            fk = F.flag("SHOFIXTI_KIA");
        check(F.getFlag(g, fl[1], fl[2]) === 1, "MAIDENS_ON_SHIP");
        check(F.getFlag(g, fp[1], fp[2]) === 3, "FOUND_PLUTO_SPATHI");
        check(F.getFlag(g, fk[1], fk[2]) === 1, "SHOFIXTI_KIA");
        check(F.getPath(g, "n_escorts") === 2, "two escorts");
        check(F.getPath(g, "escort_race[1]") === (6 | (16 & 7) << 5) &&
              F.getPath(g, "escort_crew[1]") === (30 | (16 & 8) << 4 |
              (16 & 16) << 2), "the Spathi escort");
        check(F.getPath(g, "fleet[6].allied_state") === 1, "Spathi allied");
        check(JSON.stringify(s.worlds.map(function (w) {
            return [w.planet, w.orbit].concat(w.m);
        })) === JSON.stringify([[1, 1, 0xFFFF, 0, 0], [4, 1, 0x100, 0, 0],
            [9, 1, 0, 1, 0], [5, 1, 1, 0, 6]]), "the worlds: " +
            JSON.stringify(s.worlds));
        var ix = F.parseIndex(st.disk.read("uqmsaves"));
        check(ix.ok && ix.recs[2].used === 1 && ix.recs[2].ru === 77777 &&
              ix.recs[2].where === 2 && ix.recs[2].name === "Sol",
              "the slot list's record: " + JSON.stringify(ix.recs[2]));

        /* slot 1 from hyperspace, written, then deleted */
        r = slotButtons(0);
        r.querySelector("select").value = "hyper";
        r.querySelectorAll("button")[1].click();
        q("#editor-body details").forEach(function (d) { d.open = true; });
        var cs = inputFor("cur_star"), sol = 1 +
            window.SAVEDIT_LAYOUT.stars.findIndex(function (x) {
                return x[3] === 1;
            });
        setv(cs, String(sol));
        cs.parentNode.querySelector("button").click();
        check(F.getText(st.game, "star_name") === "Sol" &&
              F.getPath(st.game, "star_index") === 1 &&
              F.getPath(st.game, "star.x") === 1752, "Sol set from the " +
              "table: " + F.getText(st.game, "star_name"));
        document.getElementById("write-slot").click();
        check(F.parseSave(st.disk.read("uqmsave.0")).status === 0,
              "slot 1 written");
        slotButtons(0).querySelectorAll("button")[2].click();
        check(!st.disk.read("uqmsave.0") &&
              !F.parseIndex(st.disk.read("uqmsaves")).recs[0].used,
              "slot 1 deleted");
        check(st.slot === -1, "the deleted slot closed");

        /* slot 3 again, for the screenshot */
        slotButtons(2).querySelectorAll("button")[0].click();
        check(st.slot === 2 && F.getPath(st.game, "res_units") === 77777,
              "slot 3 read back");
        q("#editor-body details.group").forEach(function (d, i) {
            d.open = (window.SHOT_OPEN || [0, 1, 2, 3]).indexOf(i) >= 0;
        });
        if (window.SHOT_OPEN)
            q("details.fgroup").slice(0, 3).forEach(function (d) {
                d.open = true;
            });
    } catch (e) {
        ok = false;
        out.push("ERROR: " + e.stack);
    }
    (window.ERRORS || []).forEach(function (e) {
        ok = false;
        out.push("PAGE ERROR: " + e);
    });
    var b = st && st.disk ? st.disk.b : new Uint8Array(0), bin = "", i;
    for (i = 0; i < b.length; i += 8192)
        bin += String.fromCharCode.apply(null, b.subarray(i, i + 8192));
    var pre = document.createElement("pre");
    pre.id = "result";
    pre.textContent = (ok ? "UI OK" : "UI FAILED") + "\n" + out.join("\n") +
        "\nDISK " + btoa(bin) + "\nEND\n";
    pre.style.display = "none";
    document.body.appendChild(pre);
}

var html = fs.readFileSync(path.join(dir, "index.html"), "utf8")
    .replace(/(href|src)="([\w.]+\.(css|js))"/g, function (m, a, f) {
        return a + '="file://' + path.join(dir, f) + '"';
    })
    .replace("<head>", "<head><script>window.ERRORS = [];" +
             (process.argv[4] ? "window.SHOT_OPEN = [" + process.argv[4]
              .replace(/[^0-9,]/g, "") + "];" : "") +
             "window.onerror = function (m, s, l) { " +
             "window.ERRORS.push(m + ' (' + s + ':' + l + ')'); };" +
             "</script>")
    .replace("</body>", "<script>(" + test.toString() +
             ")();</script></body>");
var page = path.join(tmp, "test.html");
fs.writeFileSync(page, html);

var base = ["--headless=new", "--disable-gpu", "--no-first-run",
            "--no-default-browser-check", "--allow-file-access-from-files",
            "--user-data-dir=" + path.join(tmp, "profile"),
            "--virtual-time-budget=20000"];
var dom = cp.execFileSync("chromium", base.concat(["--dump-dom",
    "file://" + page]), {encoding: "latin1", maxBuffer: 1 << 28,
    stdio: ["ignore", "pipe", "ignore"]});
var m = /<pre id="result"[^>]*>([\s\S]*?)\nDISK ([A-Za-z0-9+/=]*)\nEND/
    .exec(dom);
var bad = 0;
if (!m) {
    console.log("saveditui: FAIL: the page gave no result");
    bad = 1;
} else {
    console.log("saveditui: " + m[1].replace(/&lt;/g, "<")
                .replace(/&gt;/g, ">").replace(/&amp;/g, "&").trim()
                .split("\n").join("\nsaveditui: "));
    bad = /^UI OK/.test(m[1]) ? 0 : 1;
    fs.writeFileSync(out, Buffer.from(m[2], "base64"));
    console.log("saveditui: the page's disk: " + out + " (" +
                fs.statSync(out).size + " bytes)");
}
if (shot) {
    cp.execFileSync("chromium", base.concat(["--screenshot=" + shot,
        "--window-size=1280,2600", "--hide-scrollbars", "file://" + page]),
        {stdio: "ignore"});
    console.log("saveditui: the page: " + shot);
}
fs.rmSync(tmp, {recursive: true, force: true});
process.exit(bad);
