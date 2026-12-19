# Launcher candidates

The service index and clipboard current index identify activation candidates. A result’s optional candidate flag controls its Return hint. Keyboard input adds a ring to candidates, including search actions. Actions retain their existing layout. Checked categories use the delegate foreground for canvas icons and shared badge text.

## Local verification

Launcher input passed at scales 1 and 1.25 under Holonight and Fusion. Shared controls and compiled runtime checks passed with the staged QML import root. Tests cover stationary pointers, action rows, clipboard recall, categories and hints.

## V3.2a — Askpass and Polkit

The custom action layout keeps its existing geometry and pairs primary fills
with on-primary labels and hints. A keyboard ring has an inner contrasting
edge on filled actions. Cancel and Reject keep neutral surfaces. The field uses
its focus reason, and the reveal button uses visual focus.

The identity combo owns the popup. Its shared list delegates take selection
from currentIndex and keyboard indication from highlightedIndex while open.
Tests cover Escape, activation, scrolling, avatar fallback, masking, reset,
retry and cancellation. The graphics test matches the selected foreground
so dark glyphs count on light fills. Identity row captures stay in memory.

## V3.2b — Bluetooth popup

Expansion belongs to expandedId. The list shows a cursor only during keyboard
navigation while it owns focus. A nested action takes over indication. Whole-row
hover respects pointer suppression. The adapter index tracks the service ID
directly so the initial binding can resolve before the combo finishes loading.
Tests cover cancellation, discovery, removal, hover, press and nested controls.

## V3.2c — Right sidebar

The calendar and tab rail keep quiet selection under a keyboard ring. Today
sets the caption weight explicitly so the label role cannot reset it. Event
markers and unread badges remain separate. Footer actions inherit styled
tool-button focus and keep a stable icon color. Tests exercise six weeks of
dates, event visibility, active tabs, SVG and canvas artwork, and Session routing.
