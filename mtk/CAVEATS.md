# Caveats

Decisions in mtk's code where no clear rule says what is right. What goes wrong, in
mtk or outside it, is in BUGS.md.


## Windows

Popups open at a point of their parent, below and right of it, flipped or slid by
the compositor to stay on the screen; other placements are not offered. Their size
is fixed when they open.

Buffers are XRGB8888, so a window is opaque.

A window draws after the compositor's frame callback, which a hidden window does not
get. Shown again, it shows its last buffer for one frame, then the new one: the
client cannot know it is hidden, and drawing without the callback would draw for
nobody.

It needs wl_compositor 4. It draws at the integer scale the compositor asks for with
wl_compositor 6. A fractional scale is drawn at the next integer and scaled down by
the compositor; a compositor with wl_compositor 4 or 5 never asks, and there the
window stays at scale 1. A scale above 16 is drawn at 16. A window too large for
Cairo's 32767 pixels at its scale is drawn at a lower one and enlarged by the
compositor. A size the client sets is held to what scale 1 draws, 32767 a side,
the width first, then the height for a buffer below 2 GiB; one from a configure
stops at 8192.

A lost connection, a failed buffer allocation and a failed poll print why and exit
with 1: the clients have nothing to save.


## Input

One seat at a time: the oldest announced, the next one when it goes, however many
there are.

q, Ctrl+Q and Ctrl+W quit by the Latin letter on the key, from any layout of the
keymap, as Qt finds shortcuts: with Russian and US both, Ctrl+Q is the key of Q. A
keymap with no Latin layout at all has no q, and there only Esc quits.

When the keyboard leaves, the modifiers held are forgotten, and when the pointer
goes, its window hears a leave. mwc sends the keyboard's state with every enter and
releases held buttons first, so its tests cannot show either.

The cursor is loaded from the theme at its size times the scale, the theme's nearest
size. When that size is no multiple of the scale, a viewport shows it at its size
over the scale; without wp_viewporter it is shown at the largest scale below that
divides it, and so a little larger. `XCURSOR_SIZE` above 256 counts as 256.

Scrolling comes as wl_pointer 7 sends it; high resolution wheels (`axis_value120`)
are not asked for. A touchpad's distance makes a step every 15 pixels, at most 20 a
frame; a flood beyond that is dropped, not carried over.


## Colours

Colours are 8 bits a channel. One given with more (`rgb:ffff/8000/0`) is rounded to
16 and cut to the high byte, as mwc does before Motif's rules: the shadows and text
are those of the colour as it is shown.


## The loop

At most 16 watched fds and 32 timers. Timers count milliseconds on
`CLOCK_MONOTONIC`.
