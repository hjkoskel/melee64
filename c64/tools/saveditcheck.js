#!/usr/bin/env node
/*
 *  saveditcheck.js - the save disk editor's code (savedit/d81.js,
 *  savefmt.js) against the game's own (make saveditcheck):
 *
 *    1. a blank save disk: byte for byte c1541 -format's;
 *    2. test_save -w's saved games (hyper, sol, samatra) on a disk c1541
 *       wrote: read back as written; the header good; every value as
 *       game/save64.c reads it (svlayout --dump); the file made again
 *       from its block byte for byte (the packing, the header);
 *    3. random blocks and edits (fields, flags, names, records): the C
 *       reads the values written (svlayout --dump), test_save --check
 *       finds the file good, the packing round trips;
 *    4. files written, replaced and deleted on a disk: c1541 reads them
 *       back the same, and its -validate leaves the image unchanged
 *       (the BAM and the chains agree); a full disk refuses a file and
 *       keeps the old one.
 *
 *  usage: node tools/saveditcheck.js SVLAYOUT TEST_SAVE   (from c64/)
 */
"use strict";

var fs = require("fs");
var os = require("os");
var path = require("path");
var cp = require("child_process");

var D81 = require("../savedit/d81.js");
var F = require("../savedit/savefmt.js");
var L = require("../savedit/layout.js");

var svlayout = path.resolve(process.argv[2]);
var testSave = path.resolve(process.argv[3]);
var tmp = fs.mkdtempSync(path.join(os.tmpdir(), "saveditcheck"));
var bad = 0;

function fail(what) {
    if (bad++ < 20)
        console.log("saveditcheck: FAIL: " + what);
}

function same(a, b) {
    return Buffer.compare(Buffer.from(a), Buffer.from(b)) === 0;
}

function run(cmd, args) {
    return cp.execFileSync(cmd, args, {stdio: ["ignore", "pipe", "pipe"],
                                       encoding: "latin1"});
}

function c1541(args) {
    return run("c1541", args);
}

function cDump(game) {
    var p = path.join(tmp, "block.bin");
    fs.writeFileSync(p, Buffer.from(game));
    return run(svlayout, ["--dump", p]).trim().split("\n");
}

function dumpDiff(game, what) {
    var c = cDump(game), j = F.dump(game), i;
    if (c.length !== j.length) {
        fail(what + ": " + j.length + " values, the C " + c.length);
        return;
    }
    for (i = 0; i < c.length; i++)
        if (c[i] !== j[i]) {
            fail(what + ": " + j[i] + ", the C " + c[i]);
            return;
        }
}

var seed = 12345;
function rnd(n) {
    seed = (seed * 1103515245 + 12345) >>> 0;
    return Math.floor((seed >>> 8) / 16777216 * n);
}

/* 1. the blank disk */
var blankC = path.join(tmp, "blank.d81");
c1541(["-format", "uqm64 saves,sv", "d81", blankC]);
var blank = D81.blank("uqm64 saves", "sv");
if (!same(blank.b, fs.readFileSync(blankC)))
    fail("the blank disk is not c1541's");
console.log("saveditcheck: a blank disk: " + (same(blank.b,
            fs.readFileSync(blankC)) ? "c1541's, byte for byte" : "differs") +
            ", " + blank.blocksFree() + " blocks free");

/* 2. test_save's games on a disk c1541 wrote */
var scen = ["hyper", "sol", "samatra"], files = {}, args = ["-attach"];
var disk2 = path.join(tmp, "c1541.d81");
fs.copyFileSync(blankC, disk2);
args.push(disk2);
scen.forEach(function (s, i) {
    var f = path.join(tmp, s + ".prg"), x = path.join(tmp, s + "_ix.prg");
    run(testSave, ["-w", s, f, x]);
    files[s] = new Uint8Array(fs.readFileSync(f));
    args.push("-write", f, "uqmsave." + i);
    if (!i) {
        files.index = new Uint8Array(fs.readFileSync(x));
        args.push("-write", x, "uqmsaves");
    }
});
c1541(args);
var d = new D81(new Uint8Array(fs.readFileSync(disk2)));
scen.forEach(function (s, i) {
    var f = d.read("uqmsave." + i), r;
    if (!f || !same(f, files[s])) {
        fail("uqmsave." + i + " read wrong");
        return;
    }
    r = F.parseSave(f);
    if (r.status)
        fail(s + ": " + F.STATUS[r.status]);
    dumpDiff(r.game, s);
    if (!same(F.buildSave(r.game, r.prg, r.load, r.worlds), f))
        fail(s + ": the file made again differs");
    console.log("saveditcheck: " + s + ": " + f.length + " bytes, " +
                F.STATUS[r.status] + ", program " + r.prg + ", RU " +
                F.getPath(r.game, "res_units") + ", " +
                cDump(r.game).length + " values as the C reads them, " +
                (r.worlds ? r.worlds.length : "no") + " worlds");
});
/* the Sol scenario's worlds (test_save.c scenario_sol: wl_key's keys) */
(function () {
    var w = F.parseSave(files.sol).worlds, sol = F.getPath(
        F.parseSave(files.sol).game, "cur_star"), want = [[1, 1, 0x2D, 0],
        [3, 3, 0x11, 0], [4, 1, 0x100, 0], [9, 1, 0, 1]];
    if (!w || w.length !== 4 || w.some(function (x, i) {
            return x.star !== sol || x.planet !== want[i][0] ||
                x.orbit !== want[i][1] || x.m[0] !== want[i][2] ||
                x.m[1] !== want[i][3] || x.m[2];
        }))
        fail("the Sol scenario's worlds read wrong: " + JSON.stringify(w));
}());
var ix = F.parseIndex(d.read("uqmsaves"));
if (!ix.ok || !same(F.buildIndex(ix), files.index))
    fail("the slot list read or made again wrong");
var g0 = F.parseSave(files.hyper).game;
function recText(r) {
    return [r.used, r.day, r.month, r.year, r.where, r.ru, r.name].join(",");
}
if (recText(F.recordFromGame(g0, F.PRG_HYPER)) !== recText(ix.recs[0]))
    fail("the record of the game is not sv_record's: " +
         recText(F.recordFromGame(g0, F.PRG_HYPER)) + "; " +
         recText(ix.recs[0]));

/* 3. random blocks and edits */
function fileCheck(f, what, worlds) {
    var p = path.join(tmp, "check.prg"), out = "", m;
    fs.writeFileSync(p, Buffer.from(f));
    try {
        out = String(run(testSave, ["--check", p]));
    } catch (e) {
        fail(what + ": test_save --check: " + (e.stdout || e.message));
    }
    m = / (\d+) worlds/.exec(out);
    if (worlds !== undefined && (!m || +m[1] !== worlds))
        fail(what + ": test_save --check reads " + (m ? m[1] : "no") +
             " worlds, not " + worlds + ": " + out);
}

/* random worlds, at most room bytes (each world once; rnd's sequence
 * repeats its worlds after a thousand or so: then no more) */
function randWorlds(room) {
    var w = [], seen = {}, b = 0, x, k, j, miss = 0;
    room = rnd(room + 1);
    for (;;) {
        if (++miss > 10000)
            return w;
        x = {star: 1 + rnd(502), planet: 1 + rnd(16), orbit: 1 + rnd(8),
             m: [0, 0, 0]};
        for (j = 0; j < 3; j++)
            if (!rnd(3))
                x.m[j] = (rnd(0x7FFFFFFF) * 2 + 1 >>> 0) << rnd(32) >>> 0;
        k = x.star + "/" + x.planet + "/" + x.orbit;
        if (!F.wlSize(x) || seen[k] || F.wlSize(x) === 3)
            continue;
        if (b + F.wlSize(x) > room)
            return w;
        seen[k] = 1;
        miss = 0;
        b += F.wlSize(x);
        w.push(x);
    }
}

function sameWorlds(a, b) {
    return JSON.stringify(a) === JSON.stringify(b);
}

var n3 = 0, nw = 0, flags = L.flags, k, g, i, fl, v, f, r, a, list, p,
    worlds;
for (k = 0; k < 40; k++) {
    g = new Uint8Array(F.GAME);
    if (k & 1)
        for (i = 0; i < F.GAME; i++)
            g[i] = rnd(4) ? 0 : rnd(256);
    else
        g.set(F.parseSave(files[scen[k % 3]]).game);
    /* fields by path */
    list = L.game.fields;
    for (i = 0; i < 30; i++) {
        a = list[rnd(list.length)];
        if (F.STRUCT[a.kind] || a.kind === "NAME")
            continue;
        p = a.name + (a.count > 1 ? "[" + rnd(a.count) + "]" : "");
        v = rnd(0x7FFFFFFF) - (a.kind[0] === "S" ? 0x3FFFFFFF : 0);
        F.setPath(g, p, v);
    }
    F.setPath(g, "fleet[" + rnd(24) + "].loc_x", rnd(20000) - 10000);
    F.setPath(g, "enc[" + rnd(16) + "].log_y", rnd(400000) - 200000);
    F.setPath(g, "events[" + rnd(18) + "].year_index", 2155 + rnd(20));
    for (i = 0; i < 50; i++) {
        fl = flags[rnd(flags.length)];
        v = rnd(1 << fl[2]);
        F.setFlag(g, fl[1], fl[2], v);
        if (F.getFlag(g, fl[1], fl[2]) !== v)
            fail("flag " + fl[0] + " not " + v);
    }
    F.setText(g, "ship_name", ["Vindicator", "aBcDeFgHiJkLmNoP", "x",
                                "Zz-9 Q"][k % 4]);
    F.setText(g, "captain_name", ["Zelnick", "Hayes", "q"][k % 3]);
    F.setText(g, "star_name", "Test Star");
    dumpDiff(g, "random game " + k);
    if (F.getText(g, "ship_name") !== ["Vindicator", "aBcDeFgHiJkLmNo",
            "x", "Zz-9 Q"][k % 4])
        fail("the ship's name");
    worlds = randWorlds(F.FILE_MAX - (2 + 8 + F.LIST_HDR) -
                        F.zpack(g).length);
    f = F.buildSave(g, F.RESUME[k % 4], undefined, worlds);
    r = F.parseSave(f);
    if (r.status || !same(r.game, g) || !sameWorlds(r.worlds, worlds))
        fail("random game " + k + ": " + F.STATUS[r.status]);
    if (!same(F.wlEncode(F.wlDecode(F.wlEncode(worlds))),
              F.wlEncode(worlds)))
        fail("random game " + k + ": the worlds encoded again differ");
    fileCheck(f, "random game " + k, worlds.length);
    nw += worlds.length;
    /* a byte of the list changed: refused, by both */
    if (worlds.length) {
        f[f.length - 1 - rnd(F.wlEncode(worlds).length)] ^= 1 << rnd(8);
        if (!F.parseSave(f).status)
            fail("random game " + k + ": a damaged list read");
        try {
            run(testSave, ["--check", (function () {
                var p2 = path.join(tmp, "bad.prg");
                fs.writeFileSync(p2, Buffer.from(f));
                return p2;
            }())]);
            fail("random game " + k + ": test_save took a damaged list");
        } catch (e) {
            /* (refused: good) */
        }
    }
    n3++;
}
/* a list too long for the file: not built (every star's first planet
 * and its moon, a mineral each: 7 bytes a world, 7028 in all) */
try {
    F.buildSave(g, F.PRG_HYPER, undefined, (function () {
        var w = [], s, o;
        for (s = 1; s <= 502; s++)
            for (o = 1; o <= 2; o++)
                w.push({star: s, planet: 1, orbit: o, m: [1, 0, 0]});
        return w;
    }()));
    fail("a list over the file's room built");
} catch (e) {
    if (!/at most/.test(e.message))
        throw e;
}
/* the packing's edges: all zero, none zero, runs of 255 and 256 */
[0, 1, 255, 256].forEach(function (run) {
    var b = new Uint8Array(F.GAME), j;
    for (j = 0; j < F.GAME; j++)
        b[j] = run === 1 ? 1 + j % 255 : (j % (run + 7)) < run ? 0 : 9;
    if (run === 0)
        b.fill(0);
    if (!same(F.zunpack(F.zpack(b)), b))
        fail("the packing of runs " + run);
});
console.log("saveditcheck: " + n3 + " edited games (" + nw + " worlds): " +
            "the C reads the values written, test_save --check finds them " +
            "good, and damaged lists bad");

/* 4. writing on a disk */
var disk = new D81(new Uint8Array(fs.readFileSync(disk2)));
var g1 = F.parseSave(files.sol).game;
F.setPath(g1, "res_units", 99999);
F.setText(g1, "captain_name", "Editor");
var w = {"uqmsave.0": F.buildSave(g1, 4), "uqmsave.4": files.samatra,
         "uqmsave.5": files.hyper};
Object.keys(w).forEach(function (n) { disk.write(n, w[n]); });
ix.recs[4] = F.recordFromGame(F.parseSave(files.samatra).game, 4);
w.uqmsaves = F.buildIndex(ix);
disk.write("uqmsaves", w.uqmsaves);
disk.remove("uqmsave.2");
var img = path.join(tmp, "edited.d81");
fs.writeFileSync(img, Buffer.from(disk.b));
Object.keys(w).forEach(function (n) {
    var o = path.join(tmp, "out.prg");
    c1541(["-attach", img, "-read", n, o]);
    if (!same(fs.readFileSync(o), w[n]))
        fail("c1541 reads " + n + " differently");
});
var listing = c1541(["-attach", img, "-list"]);
if (/uqmsave\.2/.test(listing))
    fail("uqmsave.2 not deleted");
var val = path.join(tmp, "validated.d81");
fs.copyFileSync(img, val);
c1541(["-attach", val, "-validate"]);
if (!same(fs.readFileSync(val), fs.readFileSync(img)))
    fail("c1541 -validate changes the edited disk (the BAM)");
console.log("saveditcheck: a disk edited (3 saves and the list written, " +
            "one deleted): c1541 reads them back, -validate changes " +
            "nothing; " + disk.blocksFree() + " blocks free");

/* a full disk: a file refused, the old one kept; many files */
var big = new Uint8Array(254 * 700), full = new D81(blank.b.slice()), m;
for (m = 0; m < 4; m++)
    full.write("big" + m, big);
full.write("uqmsave.0", files.hyper);
var before = full.blocksFree(), refused = false;
try {
    full.write("uqmsave.0", new Uint8Array(254 * (before + 10)));
} catch (e) {
    refused = true;
}
if (!refused || !same(full.read("uqmsave.0"), files.hyper) ||
        full.blocksFree() !== before)
    fail("a full disk lost the old file");
for (m = 0; m < 30; m++)
    full.write("f" + m, new Uint8Array(1 + 37 * m));
for (m = 0; m < 30; m += 3)
    full.remove("f" + m);
fs.writeFileSync(img, Buffer.from(full.b));
fs.copyFileSync(img, val);
c1541(["-attach", val, "-validate"]);
if (!same(fs.readFileSync(val), fs.readFileSync(img)))
    fail("c1541 -validate changes the full disk");
for (m = 1; m < 30; m += 3) {
    c1541(["-attach", img, "-read", "f" + m, path.join(tmp, "o")]);
    if (fs.readFileSync(path.join(tmp, "o")).length !== 1 + 37 * m)
        fail("f" + m + " read back wrong");
}
console.log("saveditcheck: a full disk keeps the old file; " +
            full.files().length + " files in " + full.entries().length / 8 +
            " directory sectors (10 deleted): -validate changes nothing");

fs.rmSync(tmp, {recursive: true});
console.log("saveditcheck: " + (bad ? bad + " FAILED" : "all match"));
process.exit(bad ? 1 : 0);
