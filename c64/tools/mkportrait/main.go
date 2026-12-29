// mkportrait - a dialogue portrait for the COMM program (C64FULLUQMPORT.md
// section 7.9; tools/mkportraits.py runs it): UQM's 243 x 107 background
// scaled to COLS x ROWS multicolour cells (4 x 8 pixels each) and
// converted by mc64convert's engine (YUV matching, a little smoothing and
// saturation).
//
// usage: mkportrait [-cols N -rows N] [-stretch] [-bg N] [-blur N] IN.png OUT.raw
//        [PREVIEW.png]
//
// -cols, -rows: the cells (32 x 13, a portrait; the starbase's picture
// 40 x 25, tools/mksbpic.py).  -stretch: the whole source scaled to the
// cells (not cropped to its aspect ratio).  -bg: the background colour
// fixed (0-15; the starbase's ship icons share their picture's).  -blur:
// the smoothing (15; 0 for small sprites such as the ship icons).
//
// OUT.raw, the picture's cells row by row (main_comm.c portrait_show
// unpacks it to $E000 and sets it in the middle of the screen's 40
// columns):
//
//	the bitmap, 8 bytes a cell (the C64's layout)
//	the colours of %01 / %10 (high / low nibble), a byte a cell
//	the colour of %11, a byte a cell (colour RAM)
//	the background ($D021)
package main

import (
	"flag"
	"fmt"
	"image"
	"image/color"
	"image/png"
	"os"

	mc "mc64convert"

	"golang.org/x/image/draw"
)

const saturation = 70

var cols, rows int
var stretch bool
var bg, blur int

func main() {
	flag.IntVar(&cols, "cols", 32, "the picture's cells across")
	flag.IntVar(&rows, "rows", 13, "the picture's cells down")
	flag.BoolVar(&stretch, "stretch", false, "scale the whole source, no crop")
	flag.IntVar(&bg, "bg", -1, "the background colour fixed (0-15)")
	flag.IntVar(&blur, "blur", 15, "the smoothing (0: none, for small sprites)")
	flag.Parse()
	args := flag.Args()
	if len(args) < 2 {
		fmt.Fprintln(os.Stderr, "usage: mkportrait [-cols N -rows N] [-stretch] [-bg N] [-blur N] IN.png OUT.raw [PREVIEW.png]")
		os.Exit(2)
	}
	img, err := mc.LoadImage(args[0])
	if err != nil {
		fail(err)
	}
	w, h := cols*4, rows*8
	dst := image.NewRGBA(image.Rect(0, 0, w, h))
	// the source rows cropped (top and bottom alike) to keep its aspect
	// ratio: 243 x 107 square pixels as 256 x 8 * rows (PAL's pixels are
	// about square)
	sb := img.Bounds()
	keep := sb.Dx() * rows * 8 / (cols * 8)
	if keep > sb.Dy() || stretch {
		keep = sb.Dy()
	}
	sb.Min.Y += (sb.Dy() - keep) / 2
	sb.Max.Y = sb.Min.Y + keep
	draw.CatmullRom.Scale(dst, dst.Bounds(), img, sb, draw.Src, nil)
	r := mc.Raster{Width: w, Height: h, RGBA: dst.Pix}
	adj := mc.DefaultAdjustments()
	adj.Blur = blur
	adj.Saturation = saturation
	mc.ApplyAdjustments(&r, adj)
	opt := mc.DefaultEngineOptions()
	opt.Matching = mc.MatchYUV
	opt.BackgroundIndex = bg
	bm, err := mc.Convert(r, opt)
	if err != nil {
		fail(err)
	}
	if bm.TileCols != cols || bm.TileRows != rows {
		fail(fmt.Errorf("%d x %d cells", bm.TileCols, bm.TileRows))
	}
	bitmap, scr := bm.Bitmap, bm.ScreenRAM
	col := make([]byte, len(bm.ColorRAM))
	for i, c := range bm.ColorRAM {
		col[i] = c & 15
	}
	out := append(append(append(append([]byte{}, bitmap...), scr...),
		col...), bm.Background)
	if err := os.WriteFile(args[1], out, 0o644); err != nil {
		fail(err)
	}
	if len(args) > 2 {
		preview(args[2], bm, bitmap, scr, col)
	}
}

// preview: two pixels for each multicolour pixel across and one down,
// doubled (512 x 208)
func preview(path string, bm *mc.MCBitmap, bitmap, scr, col []byte) {
	pv := image.NewRGBA(image.Rect(0, 0, cols*16, rows*16))
	for cy := 0; cy < rows; cy++ {
		for cx := 0; cx < cols; cx++ {
			s := cy*cols + cx
			idx := [4]byte{bm.Background, scr[s] >> 4, scr[s] & 15, col[s]}
			for y := 0; y < 8; y++ {
				b := bitmap[s*8+y]
				for x := 0; x < 4; x++ {
					p := bm.Palette[idx[(b>>(6-2*uint(x)))&3]]
					c := color.RGBA{p.R, p.G, p.B, 255}
					for dy := 0; dy < 2; dy++ {
						for dx := 0; dx < 4; dx++ {
							pv.Set((cx*4+x)*4+dx, (cy*8+y)*2+dy, c)
						}
					}
				}
			}
		}
	}
	f, err := os.Create(path)
	if err != nil {
		fail(err)
	}
	defer f.Close()
	if err := png.Encode(f, pv); err != nil {
		fail(err)
	}
}

func fail(err error) {
	fmt.Fprintln(os.Stderr, "mkportrait:", err)
	os.Exit(1)
}
