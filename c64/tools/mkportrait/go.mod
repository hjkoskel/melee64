module mkportrait

go 1.27.4

// the converter, mc64convert (Go): its local copy, next to this repository
// (make portraits)
replace mc64convert => ../../../../../kokeiluita/mc64convert

require mc64convert v0.0.0-00010101000000-000000000000

require golang.org/x/image v0.48.0
