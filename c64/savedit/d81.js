/*
 *  d81.js - a 1581 disk image (.d81) in memory: its header, BAM and
 *  directory, its files read, written and deleted.  Only what the save
 *  disk needs: PRG files, one directory track (40).  Plain script: it
 *  defines the global D81 (the page and tools/saveditcheck.js use it).
 *
 *  The layout (the 1581's): 80 tracks of 40 sectors of 256 bytes.
 *  Track 40: sector 0 the header (the disk's name and id), 1 and 2 the
 *  BAM (tracks 1-40, 41-80: 6 bytes a track from offset 16, the free
 *  count and 40 bits, a set bit a free sector), 3.. the directory (8
 *  entries of 32 bytes a sector).  A file is a chain of sectors: bytes
 *  0, 1 the next track and sector (track 0: the last, byte 1 then the
 *  offset of its last byte), 254 bytes of data.
 */

var D81 = (function () {
    "use strict";

    var TRACKS = 80, SECTORS = 40, SIZE = TRACKS * SECTORS * 256;
    var DIR_TRACK = 40, PRG = 0x82;

    function offset(t, s) {
        return ((t - 1) * SECTORS + s) * 256;
    }

    /* text to the directory's characters (PETSCII: a-z as $41-$5A,
     * A-Z as $C1-$DA) and back */
    function petscii(text) {
        var out = [], i, c;
        for (i = 0; i < text.length; i++) {
            c = text.charCodeAt(i);
            if (c >= 0x61 && c <= 0x7A)
                c -= 0x20;
            else if (c >= 0x41 && c <= 0x5A)
                c += 0x80;
            out.push(c & 0xFF);
        }
        return out;
    }

    function ascii(bytes) {
        var s = "", i, c;
        for (i = 0; i < bytes.length; i++) {
            c = bytes[i];
            if (c === 0xA0)
                break;
            if (c >= 0x41 && c <= 0x5A)
                c += 0x20;
            else if (c >= 0xC1 && c <= 0xDA)
                c -= 0x80;
            s += c >= 0x20 && c < 0x7F ? String.fromCharCode(c) : "?";
        }
        return s;
    }

    function Disk(bytes) {
        if (bytes.length !== SIZE)
            throw new Error("not a D81 image: " + bytes.length +
                            " bytes, not " + SIZE);
        this.b = bytes;
        var h = this.sector(DIR_TRACK, 0);
        if (h[2] !== 0x44)
            throw new Error("not a 1581 disk (its format byte is $" +
                            h[2].toString(16) + ")");
    }

    /* a new, formatted disk (as c1541 -format "name,id" d81) */
    Disk.blank = function (name, id) {
        var b = new Uint8Array(SIZE), d, h, t, i, n, k, e;
        n = petscii(name.slice(0, 16));
        k = petscii((id + "  ").slice(0, 2));
        h = offset(DIR_TRACK, 0);
        b[h] = DIR_TRACK;
        b[h + 1] = 3;
        b[h + 2] = 0x44;
        for (i = 0; i < 16; i++)
            b[h + 4 + i] = i < n.length ? n[i] : 0xA0;
        b[h + 20] = b[h + 21] = 0xA0;
        b[h + 22] = k[0];
        b[h + 23] = k[1];
        b[h + 24] = 0xA0;
        b[h + 25] = 0x33;
        b[h + 26] = 0x44;
        b[h + 27] = b[h + 28] = 0xA0;
        for (i = 1; i <= 2; i++) {
            h = offset(DIR_TRACK, i);
            b[h] = i === 1 ? DIR_TRACK : 0;
            b[h + 1] = i === 1 ? 2 : 0xFF;
            b[h + 2] = 0x44;
            b[h + 3] = 0xBB;
            b[h + 4] = k[0];
            b[h + 5] = k[1];
            b[h + 6] = 0xC0;
            for (t = 0; t < 40; t++) {
                e = h + 16 + 6 * t;
                b[e] = 40;
                b[e + 1] = b[e + 2] = b[e + 3] = b[e + 4] = b[e + 5] = 0xFF;
            }
        }
        h = offset(DIR_TRACK, 3);
        b[h + 1] = 0xFF;
        d = new Disk(b);
        for (i = 0; i < 4; i++)
            d.use(DIR_TRACK, i);
        return d;
    };

    Disk.SIZE = SIZE;
    Disk.petscii = petscii;
    Disk.ascii = ascii;

    Disk.prototype.sector = function (t, s) {
        if (t < 1 || t > TRACKS || s < 0 || s >= SECTORS)
            throw new Error("no sector " + t + "/" + s);
        var o = offset(t, s);
        return this.b.subarray(o, o + 256);
    };

    Disk.prototype.name = function () {
        return ascii(this.sector(DIR_TRACK, 0).subarray(4, 20));
    };

    Disk.prototype.id = function () {
        return ascii(this.sector(DIR_TRACK, 0).subarray(22, 24));
    };

    /* the BAM's entry of track t: its offset in the image */
    Disk.prototype.bamAt = function (t) {
        return offset(DIR_TRACK, t <= 40 ? 1 : 2) + 16 + 6 * ((t - 1) % 40);
    };

    Disk.prototype.isFree = function (t, s) {
        return (this.b[this.bamAt(t) + 1 + (s >> 3)] >> (s & 7) & 1) === 1;
    };

    Disk.prototype.use = function (t, s) {
        var e = this.bamAt(t);
        if (!this.isFree(t, s))
            throw new Error("sector " + t + "/" + s + " already used");
        this.b[e + 1 + (s >> 3)] &= ~(1 << (s & 7));
        this.b[e]--;
    };

    Disk.prototype.release = function (t, s) {
        var e = this.bamAt(t);
        if (this.isFree(t, s))
            return;
        this.b[e + 1 + (s >> 3)] |= 1 << (s & 7);
        this.b[e]++;
    };

    Disk.prototype.freeOn = function (t) {
        return this.b[this.bamAt(t)];
    };

    /* the blocks free (the directory's track not counted, as the 1581) */
    Disk.prototype.blocksFree = function () {
        var n = 0, t;
        for (t = 1; t <= TRACKS; t++)
            if (t !== DIR_TRACK)
                n += this.freeOn(t);
        return n;
    };

    /* a free sector for a file: the first, the nearest track to the
     * directory's (39, 41, 38, 42, ...); the next, after `prev' on its
     * track, then the tracks on away from the directory (then the
     * other side's) */
    Disk.prototype.allocate = function (prev) {
        var order = [], d, t, s, i, k;
        if (!prev) {
            for (d = 1; d < 40; d++) {
                order.push(DIR_TRACK - d);
                if (DIR_TRACK + d <= TRACKS)
                    order.push(DIR_TRACK + d);
            }
        } else {
            t = prev[0];
            for (s = 1; s < SECTORS; s++) {
                k = (prev[1] + s) % SECTORS;
                if (this.isFree(t, k)) {
                    this.use(t, k);
                    return [t, k];
                }
            }
            if (t < DIR_TRACK) {
                for (i = t - 1; i >= 1; i--) order.push(i);
                for (i = DIR_TRACK + 1; i <= TRACKS; i++) order.push(i);
            } else {
                for (i = t + 1; i <= TRACKS; i++) order.push(i);
                for (i = DIR_TRACK - 1; i >= 1; i--) order.push(i);
            }
        }
        for (i = 0; i < order.length; i++) {
            t = order[i];
            if (!this.freeOn(t))
                continue;
            for (s = 0; s < SECTORS; s++)
                if (this.isFree(t, s)) {
                    this.use(t, s);
                    return [t, s];
                }
        }
        throw new Error("the disk is full");
    };

    /* the directory: its entries (those with a file and the empty ones'
     * places): {t, s, i (the entry), type, name, first: [t, s], blocks} */
    Disk.prototype.entries = function () {
        var out = [], t = DIR_TRACK, s = 3, seen = {}, sec, i, e;
        while (t) {
            if (seen[t + "/" + s])
                throw new Error("the directory loops");
            seen[t + "/" + s] = 1;
            sec = this.sector(t, s);
            for (i = 0; i < 8; i++) {
                e = sec.subarray(32 * i, 32 * i + 32);
                out.push({t: t, s: s, i: i, type: e[2],
                          name: ascii(e.subarray(5, 21)),
                          raw: Array.prototype.slice.call(e, 5, 21),
                          first: [e[3], e[4]],
                          blocks: e[30] | e[31] << 8});
            }
            t = sec[0];
            s = sec[1];
        }
        return out;
    };

    Disk.prototype.files = function () {
        return this.entries().filter(function (e) {
            return e.type !== 0;
        });
    };

    Disk.prototype.find = function (name) {
        var want = petscii(name), list = this.files(), i, j, ok;
        for (i = 0; i < list.length; i++) {
            ok = true;
            for (j = 0; j < 16; j++)
                if (list[i].raw[j] !== (j < want.length ? want[j] : 0xA0))
                    ok = false;
            if (ok)
                return list[i];
        }
        return null;
    };

    /* a file's sectors in order */
    Disk.prototype.chain = function (e) {
        var out = [], t = e.first[0], s = e.first[1], seen = {}, sec;
        while (t) {
            if (seen[t + "/" + s] || out.length > TRACKS * SECTORS)
                throw new Error("the file " + e.name + "'s chain loops");
            seen[t + "/" + s] = 1;
            out.push([t, s]);
            sec = this.sector(t, s);
            t = sec[0];
            s = sec[1];
        }
        return out;
    };

    /* a file's bytes (a PRG: its load address first) */
    Disk.prototype.read = function (name) {
        var e = typeof name === "string" ? this.find(name) : name, ch, out,
            n = 0, i, sec, last;
        if (!e)
            return null;
        ch = this.chain(e);
        out = new Uint8Array(ch.length * 254);
        for (i = 0; i < ch.length; i++) {
            sec = this.sector(ch[i][0], ch[i][1]);
            last = sec[0] ? 255 : sec[1];
            out.set(sec.subarray(2, last + 1), n);
            n += last - 1;
        }
        return out.slice(0, n);
    };

    Disk.prototype.remove = function (name) {
        var e = this.find(name), ch, i, sec;
        if (!e)
            return false;
        ch = this.chain(e);
        for (i = 0; i < ch.length; i++)
            this.release(ch[i][0], ch[i][1]);
        sec = this.sector(e.t, e.s);
        sec[32 * e.i + 2] = 0;
        return true;
    };

    /* an empty directory entry: a new sector for the directory if none
     * (track 40's next free) */
    Disk.prototype.freeEntry = function () {
        var list = this.entries(), i, last, s, sec;
        for (i = 0; i < list.length; i++)
            if (list[i].type === 0)
                return list[i];
        last = list[list.length - 1];
        for (s = 3; s < SECTORS; s++)
            if (this.isFree(DIR_TRACK, s))
                break;
        if (s === SECTORS)
            throw new Error("the directory is full");
        this.use(DIR_TRACK, s);
        sec = this.sector(last.t, last.s);
        sec[0] = DIR_TRACK;
        sec[1] = s;
        sec = this.sector(DIR_TRACK, s);
        sec.fill(0);
        sec[1] = 0xFF;
        return {t: DIR_TRACK, s: s, i: 0};
    };

    /* a PRG file written (data: its load address first); one of the
     * same name replaced, in its directory entry */
    Disk.prototype.write = function (name, data) {
        var old = this.find(name), e, need, ch = [], prev = null, i, sec,
            n, dir, raw = petscii(name);
        if (raw.length > 16)
            throw new Error("the name " + name + " is too long");
        need = Math.max(1, Math.ceil(data.length / 254));
        /* (checked before the old file goes: a full disk keeps it) */
        n = this.blocksFree() + (old ? this.chain(old).length : 0);
        if (need > n)
            throw new Error("the disk is full (" + need + " blocks " +
                            "needed, " + n + " free)");
        if (old)
            this.remove(name);
        e = old || this.freeEntry();
        for (i = 0; i < need; i++) {
            prev = this.allocate(prev);
            ch.push(prev);
        }
        for (i = 0; i < need; i++) {
            sec = this.sector(ch[i][0], ch[i][1]);
            sec.fill(0);
            n = Math.min(254, data.length - 254 * i);
            sec.set(data.subarray(254 * i, 254 * i + n), 2);
            if (i + 1 < need) {
                sec[0] = ch[i + 1][0];
                sec[1] = ch[i + 1][1];
            } else {
                sec[0] = 0;
                sec[1] = n + 1;
            }
        }
        dir = this.sector(e.t, e.s).subarray(32 * e.i, 32 * e.i + 32);
        dir.fill(0, 2);
        dir[2] = PRG;
        dir[3] = ch[0][0];
        dir[4] = ch[0][1];
        for (i = 0; i < 16; i++)
            dir[5 + i] = i < raw.length ? raw[i] : 0xA0;
        dir[30] = need & 0xFF;
        dir[31] = need >> 8;
    };

    return Disk;
}());

if (typeof module !== "undefined")
    module.exports = D81;
