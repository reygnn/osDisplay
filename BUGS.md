# Bugs

What goes wrong and is not fixed yet. A bug fixed leaves this file with its fix, which
has a test that fails without it. Decisions where no clear rule says what is right are
in CAVEATS.md.


## In osDisplay

### Size

More than about 3270 cores leave the window black at every scale. Cores from number
4096 on get no bar.

### Input

A seat beyond the first eight is taken only if it is announced again after the others
went.

### Numbers

The first sample after the start, and after a core comes back, is the average since
boot, not the load of the moment.

Memory needs `MemAvailable` in `/proc/meminfo`, which Linux has since 3.14. Without it
memory shows as full.

### Keys

q, Ctrl+Q and Ctrl+W are matched by the symbol of the active keyboard layout. With a
layout without Latin letters, such as Cyrillic or Greek, only Esc quits.

### Drawing

While the window is hidden, it gets no frames and does not draw. Shown again, it may
show the old bars for one frame.


## Outside osDisplay

Each with the program and version it was seen with, and where it is fixed upstream.

None known.
