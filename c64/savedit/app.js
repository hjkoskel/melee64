/*
 *  app.js - the save disk editor's page: a disk opened or made, its
 *  slots, a slot's game edited field by field (layout.js's fields; the
 *  story flags with checkboxes), written back.  Vanilla JS: d81.js,
 *  savefmt.js and layout.js before it.
 */

(function () {
    "use strict";

    var L = SAVEDIT_LAYOUT, F = SaveFmt, N = L.names;

    var RANGE = {U8: [0, 255], B: [0, 255], NAME: [0, 255],
                 S8: [-128, 127], U16: [0, 65535], U16A: [0, 65535],
                 S16: [-32768, 32767], U32: [0, 4294967295],
                 U32A: [0, 4294967295], S32: [-2147483648, 2147483647]};
    var MONTHS = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug",
                  "Sep", "Oct", "Nov", "Dec"];
    var TEMPLATES = {
        hyper: "Hyperspace next to Sol (test game)",
        sol: "Sol's system (test game)",
        samatra: "Before the last battle (test game)"
    };
    var ACTIVITIES = ["SUPER_MELEE", "IN_LAST_BATTLE", "IN_ENCOUNTER",
                      "IN_HYPERSPACE", "IN_INTERPLANETARY", "WON_LAST_BATTLE",
                      "IN_QUASISPACE", "IN_PLANET_ORBIT", "IN_STARBASE"];
    var ACT_FLAGS = ["CHECK_PAUSE", "IN_BATTLE", "START_ENCOUNTER",
                     "START_INTERPLANETARY", "CHECK_LOAD", "CHECK_RESTART",
                     "CHECK_ABORT", "(bit 7)"];
    var COMM_SPECIAL = {251: "the ending (outtakes, credits)",
                        252: "lander reports", 253: "the ship's menu",
                        254: "the starbase visit",
                        255: "the first ship's race"};
    var EMPTY = {20: "empty (thruster slot)", 21: "empty (jet slot)",
                 22: "empty (module slot)"};

    var st = {
        disk: null, fileName: "uqm64sv.d81", index: null, diskDirty: false,
        slot: -1, game: null, orig: null, prg: 3, load: 0xE000,
        record: null, autoRecord: true, dirty: false, open: {}
    };

    /* --- little helpers ------------------------------------------------ */

    function $(id) {
        return document.getElementById(id);
    }

    function el(tag, attrs, kids) {
        var e = document.createElement(tag), k;
        attrs = attrs || {};
        for (k in attrs) {
            if (!attrs.hasOwnProperty(k) || attrs[k] === undefined)
                continue;
            if (k === "text")
                e.textContent = attrs[k];
            else if (k === "class")
                e.className = attrs[k];
            else if (k.slice(0, 2) === "on")
                e.addEventListener(k.slice(2), attrs[k]);
            else
                e.setAttribute(k, attrs[k]);
        }
        (kids || []).forEach(function (c) {
            if (c !== null && c !== undefined)
                e.appendChild(typeof c === "string" ?
                              document.createTextNode(c) : c);
        });
        return e;
    }

    function status(text, cls) {
        var s = $("editor-status");
        s.textContent = text;
        s.className = "status " + (cls || "");
    }

    function dateText(d, m, y) {
        return d + " " + (MONTHS[m - 1] || "month " + m) + " " + y;
    }

    function hex(v, n) {
        return ("0000000" + v.toString(16).toUpperCase()).slice(-n);
    }

    function helpOf(list, name) {
        var f = L[list].fields, i;
        for (i = 0; i < f.length; i++)
            if (f[i].name === name)
                return f[i].help;
        return "";
    }

    function download(bytes, name) {
        var a = el("a", {href: URL.createObjectURL(new Blob([bytes],
                {type: "application/octet-stream"})), download: name});
        document.body.appendChild(a);
        a.click();
        setTimeout(function () {
            URL.revokeObjectURL(a.href);
            a.remove();
        }, 1000);
    }

    function readFile(input, then) {
        var f = input.files[0], r;
        if (!f)
            return;
        r = new FileReader();
        r.onload = function () {
            then(new Uint8Array(r.result), f.name);
            input.value = "";
        };
        r.readAsArrayBuffer(f);
    }

    /* --- the disk ------------------------------------------------------ */

    function useDisk(d, name) {
        closeSlot();
        st.disk = d;
        st.fileName = name;
        st.diskDirty = false;
        st.index = null;
        refresh();
    }

    function slotFile(i) {
        var f = st.disk.read(F.saveName(i));
        return f ? {bytes: f, save: F.parseSave(f)} : null;
    }

    function refresh() {
        var d = st.disk, info = $("disk-info"), gameDisk;
        $("download-d81").disabled = !d;
        if (!d) {
            info.textContent = "No disk open.";
            return;
        }
        gameDisk = !!d.find("ssfl2");
        st.index = F.parseIndex(d.read(F.INDEX_NAME));
        info.innerHTML = "";
        info.appendChild(el("span", {text: st.fileName + ': "' + d.name() +
            '", id ' + d.id() + ", " + d.blocksFree() + " blocks free" +
            (st.diskDirty ? " — changed, not downloaded yet" : "")}));
        if (gameDisk)
            info.appendChild(el("span", {class: "bad", text: "  This is " +
                "the game disk: the game refuses to save on it (use a " +
                "save disk of its own)."}));
        $("files").hidden = false;
        $("slots").hidden = false;
        dirTable();
        slotTable();
    }

    function dirTable() {
        var t = $("dir-table"), files = st.disk.files();
        t.innerHTML = "";
        t.appendChild(el("tr", {}, [el("th", {text: "File"}),
            el("th", {text: "Blocks", class: "num"}),
            el("th", {text: "Type"}), el("th", {text: "What it is"})]));
        if (!files.length)
            t.appendChild(el("tr", {}, [el("td", {colspan: 4,
                text: "(no files: a blank save disk)"})]));
        files.forEach(function (e) {
            var what = /^uqmsave\.[0-5]$/.test(e.name) ? "a saved game, slot " +
                (+e.name.slice(-1) + 1) : e.name === F.INDEX_NAME ?
                "the slot list" : "";
            t.appendChild(el("tr", {}, [el("td", {text: e.name}),
                el("td", {class: "num", text: String(e.blocks)}),
                el("td", {text: e.type === 0x82 ? "PRG" : "$" +
                          hex(e.type, 2)}),
                el("td", {text: what})]));
        });
    }

    function whereText(r) {
        return r.where === 2 ? r.name || "a solar system"
            : F.AT[r.where] || "where " + r.where;
    }

    function slotTable() {
        var t = $("slot-table"), i;
        t.innerHTML = "";
        t.appendChild(el("tr", {}, ["Slot", "Listed", "Date", "Where", "RU",
            "File", ""].map(function (h) {
                return el("th", {text: h});
            })));
        if (!st.index.ok && st.disk.find(F.INDEX_NAME))
            t.appendChild(el("tr", {}, [el("td", {colspan: 7, class: "bad",
                text: "The slot list is not this version's: the game " +
                      "shows every slot empty."})]));
        for (i = 0; i < F.SLOTS; i++)
            t.appendChild(slotRow(i));
    }

    function slotRow(i) {
        var r = st.index.recs[i], f = slotFile(i), fileCell, acts, sel;
        if (!f)
            fileCell = el("td", {class: r.used ? "bad" : "",
                text: r.used ? "missing" : "—"});
        else
            fileCell = el("td", {class: f.save.status ? "bad" : "good",
                text: Math.ceil(f.bytes.length / 254) + " blocks, " +
                      F.STATUS[f.save.status]});
        sel = el("select", {class: "template", title: "A test game to " +
                            "start this slot from"}, Object.keys(L.templates)
            .map(function (k) {
                return el("option", {value: k, text: TEMPLATES[k] || k});
            }));
        acts = el("td", {}, [
            el("button", {class: "small", text: "Edit",
                           disabled: f && f.save.game ? undefined : "",
                           onclick: function () { openSlot(i); }}), " ",
            el("button", {class: "small", text: "New from a test game:",
                           onclick: function () {
                               fromTemplate(i, sel.value);
                           }}), " ", sel, " ",
            el("button", {class: "small", text: "Delete",
                           disabled: f || r.used ? undefined : "",
                           onclick: function () { deleteSlot(i); }})]);
        return el("tr", {class: i === st.slot ? "current" : ""}, [
            el("td", {text: String(i + 1)}),
            el("td", {text: r.used ? "yes" : "empty"}),
            el("td", {text: r.used ? dateText(r.day, r.month, r.year) : ""}),
            el("td", {text: r.used ? whereText(r) : ""}),
            el("td", {class: "num", text: r.used ? String(r.ru) : ""}),
            fileCell, acts]);
    }

    function deleteSlot(i) {
        if (!confirm("Delete slot " + (i + 1) + "'s saved game from the " +
                     "disk image?"))
            return;
        st.disk.remove(F.saveName(i));
        st.index.recs[i] = {used: 0, day: 0, month: 0, year: 0, where: 0,
                            ru: 0, name: ""};
        st.disk.write(F.INDEX_NAME, F.buildIndex(st.index));
        st.diskDirty = true;
        if (st.slot === i)
            closeSlot();
        refresh();
    }

    /* --- a slot -------------------------------------------------------- */

    function openSlot(i) {
        var f = slotFile(i);
        if (!f || !f.save.game)
            return;
        startEdit(i, f.save.game, f.save.prg, f.save.load,
                  Object.assign({}, st.index.recs[i]), false,
                  f.save.worlds);
        status(f.save.status ? "Read with a problem: " +
               F.STATUS[f.save.status] + ". Writing makes the header and " +
               "the sum anew." : "Read: a good save (" + f.bytes.length +
               " bytes on the disk).", f.save.status ? "warn" : "good");
    }

    function fromTemplate(i, name) {
        var s = F.parseSave(Uint8Array.from(atob(L.templates[name]),
            function (c) { return c.charCodeAt(0); }));
        if ((slotFile(i) || st.index.recs[i].used) && !confirm("Slot " +
                (i + 1) + " has a game: replace it (when you write)?"))
            return;
        startEdit(i, s.game, s.prg, s.load, F.recordFromGame(s.game, s.prg),
                  true, s.worlds);
        status("A new game from " + (TEMPLATES[name] || name) + ": not on " +
               "the disk until you write it.", "warn");
    }

    function startEdit(i, game, prg, load, record, dirty, worlds) {
        st.slot = i;
        st.game = game.slice();
        st.orig = game.slice();
        st.worlds = copyWorlds(worlds || []);
        st.origWorlds = copyWorlds(st.worlds);
        st.prg = prg;
        st.load = load;
        st.record = record;
        st.dirty = dirty;
        $("editor").hidden = false;
        $("editor-title").textContent = "Slot " + (i + 1) + " (" +
            F.saveName(i) + ")";
        build();
        slotTable();
        $("editor").scrollIntoView({behavior: "smooth"});
    }

    function closeSlot() {
        st.slot = -1;
        st.game = null;
        $("editor").hidden = true;
        $("editor-body").innerHTML = "";
        if (st.disk && st.index)
            slotTable();
    }

    function writeSlot() {
        var f, i = st.slot, bad = document.querySelectorAll(
            "#editor-body .invalid");
        if (bad.length) {
            status(bad.length + " value(s) out of range (red): fix them " +
                   "first.", "bad");
            bad[0].focus();
            return;
        }
        if (st.autoRecord)
            st.record = F.recordFromGame(st.game, st.prg);
        try {
            f = F.buildSave(st.game, st.prg, st.load, st.worlds);
            st.disk.write(F.saveName(i), f);
            st.index.recs[i] = Object.assign({}, st.record);
            st.disk.write(F.INDEX_NAME, F.buildIndex(st.index));
        } catch (e) {
            status("Not written: " + e.message, "bad");
            return;
        }
        st.diskDirty = true;
        st.orig = st.game.slice();
        st.origWorlds = copyWorlds(st.worlds);
        st.dirty = false;
        refresh();
        build();
        status("Written: " + F.saveName(i) + " (" + f.length + " bytes, " +
               Math.ceil(f.length / 254) + " blocks) and the slot list. " +
               "Download the .d81 to keep it.", "good");
    }

    function changed() {
        st.dirty = true;
    }

    /* --- inputs bound to the game -------------------------------------- */

    function mark(inp, off, n) {
        var i, diff = false;
        for (i = 0; i < n; i++)
            if (st.game[off + i] !== st.orig[off + i])
                diff = true;
        inp.classList.toggle("changed", diff);
    }

    /* a number field (path: a scalar, or an array's element) */
    function num(path, opt) {
        var a = F.at(path), r = RANGE[a.kind], n = F.elemSize(a.kind),
            inp = el("input", {type: "number", min: r[0], max: r[1],
                               step: 1, class: opt && opt.narrow ?
                               "narrow" : undefined});
        inp.value = F.get(st.game, a.off, a.kind);
        inp.addEventListener("input", function () {
            var v = inp.value.trim(), x = Number(v);
            if (v === "" || !Number.isInteger(x) || x < r[0] || x > r[1]) {
                inp.classList.add("invalid");
                return;
            }
            inp.classList.remove("invalid");
            F.set(st.game, a.off, a.kind, x);
            mark(inp, a.off, n);
            changed();
            if (opt && opt.after)
                opt.after(x);
        });
        mark(inp, a.off, n);
        return inp;
    }

    /* a choice of values ([value, label] pairs); others kept as they are */
    function choice(path, options, opt) {
        var a = F.at(path), n = F.elemSize(a.kind),
            v = F.get(st.game, a.off, a.kind), sel = el("select", {
                class: opt && opt.narrow ? "narrow" : undefined});
        if (!options.some(function (o) { return o[0] === v; }))
            options = options.concat([[v, v + ": (not a known value)"]]);
        options.forEach(function (o) {
            sel.appendChild(el("option", {value: o[0], text: o[1]}));
        });
        sel.value = v;
        sel.addEventListener("change", function () {
            F.set(st.game, a.off, a.kind, +sel.value);
            mark(sel, a.off, n);
            changed();
            if (opt && opt.after)
                opt.after(+sel.value);
        });
        mark(sel, a.off, n);
        return sel;
    }

    /* the bits of a field as checkboxes (names: one a bit, low first) */
    function bitChecks(path, names) {
        var a = F.at(path), box = el("div", {class: "checks"});
        names.forEach(function (nm, b) {
            if (!nm)
                return;
            var c = el("input", {type: "checkbox"});
            c.checked = !!(F.get(st.game, a.off, a.kind) >> b & 1);
            c.addEventListener("change", function () {
                var v = F.get(st.game, a.off, a.kind);
                v = c.checked ? v | 1 << b : v & ~(1 << b);
                F.set(st.game, a.off, a.kind, v >>> 0);
                changed();
            });
            box.appendChild(el("label", {}, [c, " " + nm]));
        });
        return box;
    }

    /* a text (NAME: the C64's letters; B: ASCII), count - 1 at most */
    function text(path) {
        var a = F.at(path), inp = el("input", {type: "text",
            maxlength: a.count - 1});
        inp.value = F.getText(st.game, path);
        inp.addEventListener("input", function () {
            var ok = /^[\x20-\x7e]*$/.test(inp.value);
            inp.classList.toggle("invalid", !ok);
            if (!ok)
                return;
            F.setText(st.game, path, inp.value);
            mark(inp, a.off, a.count);
            changed();
        });
        mark(inp, a.off, a.count);
        return inp;
    }

    /* raw bytes as hex ("00 1F ..."; the count exactly) */
    function hexBytes(path) {
        var a = F.at(path), ta = el("textarea", {spellcheck: "false",
            rows: Math.min(12, Math.ceil(a.count / 32) + 1)}), i, s = [];
        for (i = 0; i < a.count; i++)
            s.push(hex(st.game[a.off + i], 2) + ((i + 1) % 32 ? "" : "\n"));
        ta.value = s.join(" ").replace(/\n /g, "\n").trim();
        ta.addEventListener("input", function () {
            var b = ta.value.trim().split(/\s+/).filter(Boolean), ok =
                b.length === a.count && b.every(function (x) {
                    return /^[0-9a-fA-F]{1,2}$/.test(x);
                });
            ta.classList.toggle("invalid", !ok);
            if (!ok)
                return;
            b.forEach(function (x, j) {
                st.game[a.off + j] = parseInt(x, 16);
            });
            mark(ta, a.off, a.count);
            changed();
        });
        mark(ta, a.off, a.count);
        return ta;
    }

    /* a row of a .fields grid: the name, the input, the explanation */
    function row(grid, name, input, note) {
        grid.appendChild(el("div", {class: "name", text: name}));
        grid.appendChild(el("div", {}, [input]));
        grid.appendChild(el("div", {class: "note", text: note || ""}));
    }

    /* a top-level field: its own input (by kind) or one a element */
    function field(grid, name, opt) {
        var f = L.game.fields.filter(function (x) {
            return x.name === name;
        })[0], i;
        placed[name] = 1;
        opt = opt || {};
        if (opt.input) {
            row(grid, name, opt.input(name), opt.note || f.help);
        } else if (f.kind === "NAME" || opt.text) {
            row(grid, name, text(name), f.help);
        } else if (f.count === 1) {
            row(grid, name, num(name), f.help);
        } else if (f.kind === "B" && f.count > 32) {
            row(grid, name + " (" + f.count + " bytes)", hexBytes(name),
                f.help);
        } else {
            for (i = 0; i < f.count; i++)
                row(grid, name + "[" + i + "]" + (opt.labels ? " " +
                    opt.labels[i] : ""), opt.each ? opt.each(name + "[" +
                    i + "]", i) : num(name + "[" + i + "]"),
                    i ? "" : f.help);
        }
    }

    /* a struct's fields as a table: rows (labels), one input a cell */
    function structTable(path, list, rows, cells) {
        var t = el("table", {class: "grid-table small"}), fl =
            L[list].fields, head = [el("th", {text: "#"})];
        fl.forEach(function (f) {
            var c = f.count > 1 ? f.count : 1, i;
            for (i = 0; i < c; i++)
                head.push(el("th", {title: f.help, text: f.name +
                                    (f.count > 1 ? "[" + i + "]" : "")}));
        });
        t.appendChild(el("tr", {}, head));
        rows.forEach(function (label, r) {
            var tr = el("tr", {}, [el("td", {text: label})]);
            fl.forEach(function (f) {
                var c = f.count > 1 ? f.count : 1, i, p;
                for (i = 0; i < c; i++) {
                    p = path + "[" + r + "]." + f.name +
                        (f.count > 1 ? "[" + i + "]" : "");
                    tr.appendChild(el("td", {}, [cells && cells[f.name] ?
                        cells[f.name](p) : num(p)]));
                }
            });
            t.appendChild(tr);
        });
        return el("div", {class: "scroll"}, [t]);
    }

    function group(id, title, intro, fill) {
        var content = el("div", {class: "content"}), d;
        if (intro)
            content.appendChild(el("p", {class: "help", text: intro}));
        fill(content);
        d = el("details", {class: "group"}, [el("summary", {text: title}),
                                             content]);
        d.open = !!st.open[id];
        d.addEventListener("toggle", function () {
            st.open[id] = d.open;
        });
        return d;
    }

    function grid(parent) {
        var g = el("div", {class: "fields"});
        parent.appendChild(g);
        return g;
    }

    /* value lists */
    function named(list, from) {
        return list.map(function (n, i) {
            return [i + (from || 0), i + (from || 0) + ": " + n];
        });
    }

    function raceChoice(p) {
        return choice(p, named(N.races));
    }

    function eventChoice(p) {
        return choice(p, named(N.events).concat([[255, "255: none"]]));
    }

    function moduleChoice(p) {
        return choice(p, named(N.modules).concat(Object.keys(EMPTY)
            .map(function (k) { return [+k, k + ": " + EMPTY[k]]; })));
    }

    function starOptions() {
        var o = [[0, "0: none"]], i, s, sp;
        L.stars.forEach(function (s, i) {
            sp = N.specials[s[3]];
            o.push([i + 1, (i + 1) + ": " + (s[7] ? s[7] + " " : "") + s[8] +
                    " (" + s[0] + ", " + s[1] + ")" + (sp ? " — " +
                    sp.replace("_DEFINED", "") : "")]);
        });
        for (i = 0; i < 16; i++)
            o.push([504 + i, (504 + i) + ": QuasiSpace portal " + i]);
        return o;
    }

    /* stars64.c uqm_set_star: the star's record and name from the table */
    function setStar(cur) {
        var s = L.stars[cur - 1];
        if (!s)
            return false;
        ["x", "y", "type", "index", "prefix", "postfix"].forEach(
            function (k, i) {
                F.setPath(st.game, "star." + k, s[i]);
            });
        F.setPath(st.game, "star_index", s[3]);
        F.setPath(st.game, "star_rainbow", s[6]);
        F.setText(st.game, "star_pre", s[7]);
        F.setText(st.game, "star_name", s[8]);
        return true;
    }

    /* --- the editor ---------------------------------------------------- */

    var placed;

    function build() {
        var body = $("editor-body"), y = window.scrollY;
        placed = {};
        body.innerHTML = "";
        body.appendChild(group("resume", "The save: where the game goes on, " +
            "the slot list's record", "The header names the program the " +
            "game goes on in. The record is what the Load Game list shows.",
            fillResume));
        body.appendChild(group("ship", "Captain, ship, crew and money", null,
            fillShip));
        body.appendChild(group("modules", "The flagship's modules", "Each " +
            "slot holds a module, or the empty value of its kind of slot.",
            fillModules));
        body.appendChild(group("escorts", "Escort ships", "Each escort " +
            "packs its race, crew and captain's name into two bytes.",
            fillEscorts));
        body.appendChild(group("clock", "Date and timed events", "The " +
            "event queue holds when each timed story event happens; " +
            "n_events of its 18 entries are used, soonest first.",
            fillClock));
        body.appendChild(group("place", "Position, star and travel", null,
            fillPlace));
        body.appendChild(group("flags", "Story flags (game state)", "UQM's " +
            "game state bits: what the story remembers. One-bit flags are " +
            "checkboxes; wider ones numbers. Explanations are UQM's own " +
            "comments where it has them.", fillFlags));
        body.appendChild(group("fleets", "Fleets and spheres of influence",
            "One row per race (UQM's avail_race_q).", fillFleets));
        body.appendChild(group("enc", "Hyperspace encounters", "The alien " +
            "fleets met in hyperspace: n_enc of 16 used.", fillEnc));
        body.appendChild(group("activity", "Activity and conversation", null,
            fillActivity));
        body.appendChild(group("hyper", "Hyperspace bookkeeping", "Kept " +
            "while the ship's menu runs, so hyperspace goes on exactly as " +
            "it was.", fillHyper));
        body.appendChild(group("worlds", "Worlds: lander nodes taken",
            "Each world the lander took something from, with bit masks of " +
            "the mineral, energy and life nodes taken there (they stay " +
            "gone). The oldest first. A load puts the newest that fit in " +
            F.WL_RAM + " bytes in memory, and only those are remembered " +
            "while playing; a save writes them back with the older ones " +
            "of the save the game came from.", fillWorlds));
        body.appendChild(group("groups", "Battle groups (internal)", "The " +
            "ship groups met in solar systems.", fillGroups));
        var rest = L.game.fields.filter(function (f) {
            return !placed[f.name];
        });
        if (rest.length)
            body.appendChild(group("rest", "Other fields", null,
                function (c) {
                    var g = grid(c);
                    rest.forEach(function (f) { field(g, f.name); });
                }));
        window.scrollTo(0, y);
    }

    function fillResume(c) {
        var g = grid(c), prg, load, r = st.record, auto, rg, recInputs = [];
        prg = el("select", {}, Object.keys(N.programs).map(function (k) {
            return el("option", {value: k, text: k + ": " + N.programs[k] +
                (F.RESUME.indexOf(+k) < 0 ? " (the game refuses it)" : "")});
        }));
        prg.value = st.prg;
        prg.addEventListener("change", function () {
            st.prg = +prg.value;
            changed();
        });
        row(g, "program", prg, "The program the game goes on in: HYPER " +
            "(hyperspace), SOLARSYS (a solar system), ORBIT (in orbit), " +
            "COMM (the starbase).");
        load = el("input", {type: "text", value: "$" + hex(st.load, 4)});
        load.addEventListener("input", function () {
            var m = /^\$?([0-9a-fA-F]{1,4})$/.exec(load.value.trim());
            load.classList.toggle("invalid", !m);
            if (m)
                st.load = parseInt(m[1], 16);
        });
        row(g, "load address", load, "The PRG file's load address (the " +
            "game loads saves to its own place; any value works).");
        c.appendChild(el("h3", {text: "The slot list's record"}));
        auto = el("input", {type: "checkbox"});
        auto.checked = st.autoRecord;
        auto.addEventListener("change", function () {
            st.autoRecord = auto.checked;
            recInputs.forEach(function (x) { x.disabled = auto.checked; });
        });
        c.appendChild(el("p", {class: "help"}, [el("label", {}, [auto,
            " Make the record from the game when writing (as the game " +
            "does: its date, RU, where, the star's name)"])]));
        rg = grid(c);
        function recNum(key, lo, hi, note) {
            var inp = el("input", {type: "number", min: lo, max: hi,
                                   value: r[key]});
            inp.addEventListener("input", function () {
                var x = Number(inp.value);
                var ok = inp.value !== "" && Number.isInteger(x) &&
                         x >= lo && x <= hi;
                inp.classList.toggle("invalid", !ok);
                if (ok)
                    r[key] = x;
            });
            recInputs.push(inp);
            row(rg, key, inp, note);
        }
        var used = el("input", {type: "checkbox"});
        used.checked = !!r.used;
        used.addEventListener("change", function () {
            r.used = used.checked ? 1 : 0;
        });
        recInputs.push(used);
        row(rg, "used", used, "Listed: the game offers it on Load Game.");
        recNum("day", 0, 255, "The date shown.");
        recNum("month", 0, 255, "");
        recNum("year", 0, 65535, "");
        var where = el("select", {}, F.AT.map(function (t, i) {
            return el("option", {value: i, text: i + ": " + t});
        }));
        where.value = r.where;
        where.addEventListener("change", function () { r.where = +where.value; });
        recInputs.push(where);
        row(rg, "where", where, "Where it was saved (a solar system shows " +
            "the star's name).");
        recNum("ru", 0, 4294967295, "The RU shown.");
        var nm = el("input", {type: "text", maxlength: F.NAME_LEN,
                              value: r.name});
        nm.addEventListener("input", function () { r.name = nm.value; });
        recInputs.push(nm);
        row(rg, "name", nm, "The star's name (in a solar system).");
        recInputs.forEach(function (x) { x.disabled = st.autoRecord; });
    }

    function fillShip(c) {
        var g = grid(c);
        field(g, "ship_name");
        field(g, "captain_name");
        field(g, "res_units");
        field(g, "crew_enlisted");
        field(g, "fuel", {input: function (p) {
            var shown = el("span", {class: "note"}), inp = num(p, {
                after: function (v) { shown.textContent = " = " +
                    (v / 100).toFixed(2) + " units"; }});
            shown.textContent = " = " + (F.getPath(st.game, p) / 100)
                .toFixed(2) + " units";
            return el("div", {}, [inp, shown]);
        }});
        field(g, "landers");
        field(g, "bio_mass");
        field(g, "element_mass");
        field(g, "elements", {labels: N.elements});
        field(g, "crew_cost");
        field(g, "fuel_cost");
        field(g, "module_cost", {labels: N.modules});
    }

    function fillModules(c) {
        var g = grid(c);
        field(g, "drive_slots", {each: moduleChoice});
        field(g, "jet_slots", {each: moduleChoice});
        field(g, "module_slots", {each: moduleChoice});
    }

    function fillEscorts(c) {
        var g = grid(c), t, i;
        field(g, "n_escorts");
        placed.escort_race = placed.escort_crew = 1;
        t = el("table", {class: "grid-table small"}, [el("tr", {}, [
            el("th", {text: "#"}), el("th", {text: "race"}),
            el("th", {text: "crew (0-63)"}),
            el("th", {text: "captain's name (0-31)"}),
            el("th", {text: "escort_race, escort_crew"})])]);
        for (i = 0; i < 12; i++)
            t.appendChild(escortRow(i));
        c.appendChild(el("p", {class: "help", text: "Race: the ship " +
            "(0-22). Crew: at most the ship's own (42 the largest). The " +
            "captain's name: 0-15 the race's names, 16 Fwiffo. Rows past " +
            "n_escorts are unused."}));
        c.appendChild(t);
    }

    function escortRow(i) {
        var pr = "escort_race[" + i + "]", pc = "escort_crew[" + i + "]",
            raw = el("span", {class: "note"}), race, crew, name;
        function get() {
            var er = F.getPath(st.game, pr), ec = F.getPath(st.game, pc);
            return {race: er & 31, crew: ec & 63, name: er >> 5 |
                    (ec & 0x80) >> 4 | (ec & 0x40) >> 2, er: er, ec: ec};
        }
        function put(race, crew, name) {
            F.setPath(st.game, pr, race | (name & 7) << 5);
            F.setPath(st.game, pc, crew | (name & 8) << 4 | (name & 16) << 2);
            show();
            changed();
        }
        function show() {
            var e = get();
            raw.textContent = "$" + hex(e.er, 2) + ", $" + hex(e.ec, 2);
        }
        var e = get();
        race = el("select", {}, N.races.slice(0, 23).map(function (n, k) {
            return el("option", {value: k, text: k + ": " + n});
        }).concat(e.race > 22 ? [el("option", {value: e.race,
            text: String(e.race)})] : []));
        race.value = e.race;
        crew = el("input", {type: "number", min: 0, max: 63, value: e.crew});
        name = el("input", {type: "number", min: 0, max: 31, value: e.name});
        function upd() {
            var cv = Number(crew.value), nv = Number(name.value),
                okc = Number.isInteger(cv) && cv >= 0 && cv <= 63,
                okn = Number.isInteger(nv) && nv >= 0 && nv <= 31;
            crew.classList.toggle("invalid", !okc);
            name.classList.toggle("invalid", !okn);
            if (okc && okn)
                put(+race.value, cv, nv);
        }
        race.addEventListener("change", upd);
        crew.addEventListener("input", upd);
        name.addEventListener("input", upd);
        show();
        return el("tr", {}, [el("td", {text: String(i)}), el("td", {}, [race]),
            el("td", {}, [crew]), el("td", {}, [name]), el("td", {}, [raw])]);
    }

    function fillClock(c) {
        var g = grid(c), rows = [], i;
        ["day_index", "month_index", "year_index", "tick_count",
         "day_in_ticks", "n_events", "ev_held"].forEach(function (n) {
            field(g, n);
        });
        placed.events = 1;
        for (i = 0; i < 18; i++)
            rows.push(String(i));
        c.appendChild(structTable("events", "ev", rows,
                                  {func_index: eventChoice}));
    }

    function fillPlace(c) {
        var g = grid(c), sel;
        field(g, "cur_star", {input: function (p) {
            sel = choice(p, starOptions());
            var b = el("button", {class: "small", text: "Set the star's " +
                "fields from the table", onclick: function () {
                    if (setStar(F.getPath(st.game, p))) {
                        changed();
                        build();
                        status("The star's record and name set from the " +
                               "star table (as the game's uqm_set_star).",
                               "good");
                    } else
                        status("No star in the table for that value.",
                               "warn");
                }});
            return el("div", {}, [sel, b]);
        }});
        ["star_index", "star_rainbow"].forEach(function (n) { field(g, n); });
        field(g, "star_pre", {text: true});
        field(g, "star_name", {text: true});
        placed.star = 1;
        L.star.fields.forEach(function (f) {
            row(g, "star." + f.name, num("star." + f.name), f.help);
        });
        ["log_x", "log_y", "autopilot_x", "autopilot_y", "ip_x", "ip_y",
         "ip_planet", "in_orbit", "ship_x", "ship_y", "ship_facing",
         "hyper_checks"].forEach(function (n) { field(g, n); });
        field(g, "hyper_entry", {input: function (p) {
            return choice(p, [[0, "0: appear (HYPER_APPEAR)"],
                              [1, "1: resume (HYPER_RESUME)"]]);
        }});
        placed.velocity = 1;
        c.appendChild(el("h3", {text: "Velocity"}));
        var vg = grid(c);
        L.vel.fields.forEach(function (f) {
            row(vg, "velocity." + f.name, num("velocity." + f.name), f.help);
        });
    }

    function fillFlags(c) {
        var tools = el("div", {class: "flag-tools"}), search = el("input", {
            type: "text", placeholder: "Search names and explanations"}),
            onlySet = el("input", {type: "checkbox"}), groups = {}, order = [],
            rows = [];
        placed.state = 1;
        tools.appendChild(search);
        tools.appendChild(el("label", {}, [onlySet, " only flags not 0"]));
        tools.appendChild(el("button", {class: "small", text: "Open all",
            onclick: function () { setOpen(true); }}));
        tools.appendChild(el("button", {class: "small", text: "Close all",
            onclick: function () { setOpen(false); }}));
        c.appendChild(tools);
        L.flags.forEach(function (f) {
            if (!groups[f[3]]) {
                groups[f[3]] = {rows: [], box: el("div", {class: "flags"})};
                order.push(f[3]);
            }
            var r = flagRow(f);
            groups[f[3]].rows.push(r);
            rows.push(r);
            r.cells.forEach(function (x) { groups[f[3]].box.appendChild(x); });
        });
        order.forEach(function (gname) {
            var gr = groups[gname];
            gr.count = el("span", {class: "count"});
            gr.d = el("details", {class: "fgroup"}, [el("summary", {},
                [gname + " ", gr.count]), gr.box]);
            gr.d.open = !!st.open["fg:" + gname];
            gr.d.addEventListener("toggle", function () {
                st.open["fg:" + gname] = gr.d.open;
            });
            c.appendChild(gr.d);
        });
        function counts() {
            order.forEach(function (gname) {
                var gr = groups[gname], n = gr.rows.filter(function (r) {
                    return r.value() !== 0;
                }).length;
                gr.count.textContent = "(" + gr.rows.length + " flags, " + n +
                                       " not 0)";
            });
        }
        function filter() {
            var q = search.value.trim().toLowerCase();
            order.forEach(function (gname) {
                var gr = groups[gname], any = false;
                gr.rows.forEach(function (r) {
                    var show = (!q || r.text.indexOf(q) >= 0) &&
                               (!onlySet.checked || r.value() !== 0);
                    r.cells.forEach(function (x) { x.hidden = !show; });
                    any = any || show;
                });
                gr.d.hidden = !any;
                if (q && any)
                    gr.d.open = true;
            });
        }
        function setOpen(v) {
            order.forEach(function (gname) { groups[gname].d.open = v; });
        }
        search.addEventListener("input", filter);
        onlySet.addEventListener("change", filter);
        c.addEventListener("change", counts);
        counts();
    }

    function flagRow(f) {
        var name = f[0], start = f[1], bits = f[2], max = Math.pow(2, bits) - 1,
            v = F.getFlag(st.game, start, bits), inp, label, cells;
        label = el("div", {class: "fname" + (v ? " set" : ""), text: name});
        function origDiff() {
            return F.getFlag(st.game, start, bits) !==
                   F.getFlag(st.orig, start, bits);
        }
        if (bits === 1) {
            inp = el("input", {type: "checkbox"});
            inp.checked = !!v;
            inp.addEventListener("change", function () {
                F.setFlag(st.game, start, 1, inp.checked ? 1 : 0);
                label.classList.toggle("set", inp.checked);
                inp.classList.toggle("changed", origDiff());
                changed();
            });
        } else {
            inp = el("input", {type: "number", min: 0, max: max, value: v});
            inp.addEventListener("input", function () {
                var x = Number(inp.value), ok = inp.value !== "" &&
                    Number.isInteger(x) && x >= 0 && x <= max;
                inp.classList.toggle("invalid", !ok);
                if (!ok)
                    return;
                F.setFlag(st.game, start, bits, x);
                label.classList.toggle("set", x !== 0);
                inp.classList.toggle("changed", origDiff());
                changed();
            });
        }
        inp.classList.toggle("changed", origDiff());
        cells = [label, el("div", {}, [inp]), el("div", {class: "fnote"}, [
            el("span", {class: "bits", text: "bit " + start + (bits > 1 ?
                ", " + bits + " bits (0-" + max + ")" : "")}), f[4]])];
        return {cells: cells, text: (name + " " + f[4] + " " + f[3])
                .toLowerCase(), value: function () {
                    return F.getFlag(st.game, start, bits);
                }};
    }

    function fillFleets(c) {
        placed.fleet = 1;
        c.appendChild(structTable("fleet", "fleet", N.races, {
            allied_state: function (p) {
                return choice(p, [[0, "0: dead"], [1, "1: ally"],
                                  [2, "2: enemy"]]);
            },
            func_index: eventChoice
        }));
        c.appendChild(el("p", {class: "help", text: "Hover a column's " +
            "name for its explanation. Strength 0: no sphere; 65535: " +
            "handled apart (the Sa-Matra)."}));
    }

    function fillEnc(c) {
        var g = grid(c), rows = [], i;
        field(g, "n_enc");
        placed.enc = 1;
        for (i = 0; i < 16; i++)
            rows.push(String(i));
        c.appendChild(structTable("enc", "enc", rows, {type: raceChoice}));
    }

    function fillActivity(c) {
        var g = grid(c), a = F.at("activity");
        placed.activity = 1;
        var lo = el("select", {}, ACTIVITIES.map(function (n, i) {
            return el("option", {value: i, text: i + ": " + n});
        }));
        var cur = F.get(st.game, a.off, a.kind) & 0xFF;
        if (cur >= ACTIVITIES.length)
            lo.appendChild(el("option", {value: cur, text: String(cur)}));
        lo.value = cur;
        lo.addEventListener("change", function () {
            var v = F.get(st.game, a.off, a.kind);
            F.set(st.game, a.off, a.kind, (v & 0xFF00) | +lo.value);
            changed();
        });
        row(g, "activity (low byte)", lo, helpOf("game", "activity"));
        row(g, "activity (high byte)", bitChecks("activity", [0, 0, 0, 0, 0,
            0, 0, 0].map(function () { return null; }).concat(ACT_FLAGS)),
            "UQM's activity flags (IN_BATTLE: a battle is on; " +
            "START_ENCOUNTER, START_INTERPLANETARY: about to start one).");
        field(g, "comm", {input: function (p) {
            var o = named(N.conversations).map(function (x) {
                return [x[0], x[1] + " conversation"];
            });
            Object.keys(COMM_SPECIAL).forEach(function (k) {
                o.push([+k, k + ": " + COMM_SPECIAL[k]]);
            });
            return choice(p, o);
        }});
        field(g, "comm_step");
        field(g, "comm_resume");
    }

    function fillHyper(c) {
        var g = grid(c);
        ["seed", "fuel_ticks", "hyper_dx", "hyper_dy", "hyper_extra",
         "portal_x", "portal_y", "hy_facing", "hy_status", "hy_turn_wait",
         "hy_thrust_wait", "hy_special", "hy_rx", "hy_ry"].forEach(
            function (n) { field(g, n); });
        field(g, "hy_flags", {input: function (p) {
            return bitChecks(p, ["the current star was there",
                "the current star hit", "a portal was there",
                "a portal hit"]);
        }});
    }

    /* --- the worlds' list (game/worlds64.h) ---------------------------- */

    function copyWorlds(w) {
        return w.map(function (x) {
            return {star: x.star, planet: x.planet, orbit: x.orbit,
                    m: x.m.slice()};
        });
    }

    function worldKey(w) {
        return w.star + "/" + w.planet + "/" + w.orbit;
    }

    function orbitText(o) {
        return o === 1 ? "the planet" : "moon " + (o - 1);
    }

    function fillWorlds(c) {
        var info = el("p", {class: "help"}), box = el("div"),
            stars = starOptions().filter(function (o) {
                return o[0] >= 1 && o[0] <= 502;
            });

        /* the list's size, the file's, what a load keeps in memory */
        function summary() {
            var b = F.wlEncode(st.worlds).length, file, ram =
                F.wlInRam(st.worlds), z = F.zpack(st.game).length;
            file = 2 + 8 + z + F.LIST_HDR + b;
            info.textContent = st.worlds.length + " world(s), " + b +
                " bytes; the save file " + file + " of " + F.FILE_MAX +
                " bytes at most" + (file > F.FILE_MAX ? " — TOO BIG, " +
                "remove the oldest" : "") + ". A load keeps the newest " +
                ram + " in memory.";
            info.classList.toggle("invalid", file > F.FILE_MAX);
        }

        function changedWorlds() {
            changed();
            summary();
            table();
        }

        function hexInput(w, j) {
            var o = st.origWorlds.filter(function (x) {
                    return worldKey(x) === worldKey(w);
                })[0], inp = el("input", {type: "text", class: "narrow",
                    maxlength: 8, title: "bits of the nodes taken (hex)"});
            inp.value = hex(w.m[j], 8);
            inp.classList.toggle("changed", !o || o.m[j] !== w.m[j]);
            inp.addEventListener("change", function () {
                var v = inp.value.trim();
                if (!/^[0-9a-fA-F]{1,8}$/.test(v)) {
                    inp.classList.add("invalid");
                    return;
                }
                w.m[j] = parseInt(v, 16) >>> 0;
                changedWorlds();
            });
            return el("span", {class: "mask"}, [inp, el("span", {class:
                "note", text: " " + w.m[j].toString(2).split("")
                .filter(function (b) { return b === "1"; }).length})]);
        }

        function table() {
            var t = el("table", {class: "grid-table small"}), ram =
                st.worlds.length - F.wlInRam(st.worlds), seen = {};
            t.appendChild(el("tr", {}, ["#", "star", "planet", "orbit",
                "minerals", "energy", "life", "", ""].map(function (h) {
                    return el("th", {text: h});
                })));
            st.worlds.forEach(function (w, i) {
                var sel = el("select"), pl = el("input", {type: "number",
                    min: 1, max: 16, class: "narrow"}), orb = el("select"),
                    k, dup, j, none;
                stars.forEach(function (o) {
                    sel.appendChild(el("option", {value: o[0], text: o[1]}));
                });
                sel.value = w.star;
                sel.addEventListener("change", function () {
                    w.star = +sel.value;
                    changedWorlds();
                });
                pl.value = w.planet;
                pl.addEventListener("change", function () {
                    var v = +pl.value;
                    if (!Number.isInteger(v) || v < 1 || v > 16) {
                        pl.classList.add("invalid");
                        return;
                    }
                    w.planet = v;
                    changedWorlds();
                });
                for (j = 1; j <= 8; j++)
                    orb.appendChild(el("option", {value: j,
                                                  text: orbitText(j)}));
                orb.value = w.orbit;
                orb.addEventListener("change", function () {
                    w.orbit = +orb.value;
                    changedWorlds();
                });
                k = worldKey(w);
                dup = seen[k];
                seen[k] = 1;
                sel.classList.toggle("invalid", !!dup);
                if (dup)
                    sel.title = "this world is in the list already";
                none = !w.m[0] && !w.m[1] && !w.m[2];
                t.appendChild(el("tr", {}, [
                    el("td", {text: String(i + 1)}),
                    el("td", {}, [sel]), el("td", {}, [pl]),
                    el("td", {}, [orb]),
                    el("td", {}, [hexInput(w, 0)]),
                    el("td", {}, [hexInput(w, 1)]),
                    el("td", {}, [hexInput(w, 2)]),
                    el("td", {class: "note", text: none ? "(no bit: not " +
                        "written)" : i >= ram ? "in memory" : "on disk"}),
                    el("td", {}, [el("button", {type: "button", text:
                        "Remove", onclick: function () {
                            st.worlds.splice(i, 1);
                            changedWorlds();
                        }})])]));
            });
            box.innerHTML = "";
            box.appendChild(el("div", {class: "scroll"}, [t]));
        }

        c.appendChild(info);
        c.appendChild(el("p", {class: "help", text: "A mask's bit n is " +
            "the world's node n of that kind (the generator's order); the " +
            "number after it counts the bits. Orbit: the planet itself or " +
            "one of its moons (Earth's moon 1 is the starbase, moon 2 the " +
            "Moon)."}));
        c.appendChild(box);
        c.appendChild(el("div", {class: "buttons"}, [
            el("button", {type: "button", text: "Add a world (the newest)",
                onclick: function () {
                    var cur = F.getPath(st.game, "cur_star");
                    st.worlds.push({star: cur >= 1 && cur <= 502 ? cur : 1,
                        planet: Math.max(1, F.getPath(st.game,
                                                       "ip_planet")),
                        orbit: Math.max(1, F.getPath(st.game, "in_orbit")),
                        m: [1, 0, 0]});
                    changedWorlds();
                }}),
            el("button", {type: "button", text: "Remove all",
                onclick: function () {
                    if (st.worlds.length && confirm("Remove all " +
                            st.worlds.length + " worlds?")) {
                        st.worlds = [];
                        changedWorlds();
                    }
                }})]));
        summary();
        table();
    }

    function fillGroups(c) {
        var g = grid(c);
        ["grp_ref", "grp_def_len", "grp_star", "grp_day", "grp_month",
         "grp_year", "grp_last_enc", "grp_list", "grp_list_n",
         "grp_used", "grp_pool"].forEach(function (n) { field(g, n); });
    }

    /* --- the page's buttons -------------------------------------------- */

    $("open-d81").addEventListener("change", function () {
        readFile(this, function (b, name) {
            try {
                useDisk(new D81(b), name);
            } catch (e) {
                alert("Not opened: " + e.message);
            }
        });
    });
    $("new-disk").addEventListener("click", function () {
        if (st.diskDirty && !confirm("The open disk has changes not " +
                                     "downloaded. Start a new one?"))
            return;
        useDisk(D81.blank("uqm64 saves", "sv"), "uqm64sv.d81");
        st.diskDirty = true;
        refresh();
    });
    $("download-d81").addEventListener("click", function () {
        download(st.disk.b, st.fileName);
        st.diskDirty = false;
        refresh();
    });
    $("write-slot").addEventListener("click", writeSlot);
    $("revert-slot").addEventListener("click", function () {
        if (st.slot >= 0 && slotFile(st.slot))
            openSlot(st.slot);
        else
            closeSlot();
    });
    $("close-slot").addEventListener("click", function () {
        if (st.dirty && !confirm("Close without writing the changes?"))
            return;
        closeSlot();
    });
    $("export-prg").addEventListener("click", function () {
        try {
            download(F.buildSave(st.game, st.prg, st.load, st.worlds),
                     F.saveName(st.slot) + ".prg");
        } catch (e) {
            status("Not exported: " + e.message, "bad");
        }
    });
    $("import-prg").addEventListener("change", function () {
        readFile(this, function (b, name) {
            var s = F.parseSave(b);
            if (!s.game) {
                status(name + ": " + F.STATUS[s.status] + ", not imported.",
                       "bad");
                return;
            }
            startEdit(st.slot, s.game, s.prg, s.load,
                      F.recordFromGame(s.game, s.prg), true, s.worlds);
            status(name + " imported (" + F.STATUS[s.status] + "): not on " +
                   "the disk until you write it.", s.status ? "warn" : "good");
        });
    });
    /* (the page's state, for tools/saveditui.js's test) */
    window.SAVEDIT_STATE = st;
    window.addEventListener("beforeunload", function (e) {
        if (st.diskDirty || st.dirty) {
            e.preventDefault();
            e.returnValue = "";
        }
    });
}());
