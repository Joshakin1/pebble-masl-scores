# Changelog

This file holds the patch notes for each release, newest first, and points
to the app store description.

For each release:

1. Set `version` in `package.json`.
2. Add a section under [Releases](#releases) with the version and date, and
   the changes under **Added**, **Changed** or **Fixed**. Paste those notes
   into the store's release notes.
3. If the release changes something the description mentions, update
   `store/description.txt` and paste it into the listing.

## Store description

The text for the app store listing is in
[store/description.txt](store/description.txt), as plain text ready to paste.
Its style follows the MASL Watchface listing: section titles in capitals and
• bullets.

## Releases

### 1.1.0 (not yet released)

**Added**

- Setting to write where games stream as two letters ("on GZ" instead of
  "on Golazo"), using the same codes as MASL Watchface. Saves room on small
  screens.

**Changed**

- The schedule opens on today's games: a live game if there is one, else the
  first game today or the next one coming up, else the most recent final.
  Refreshes keep your place.

### 1.0.0 (2026-12-09)

First release.

**Added**
- Schedule of up to 30 games with scores, live period, final results and team
  logos on color watches
- Start times and where each upcoming game streams
- Division standings with tiebreak stats
- Auto-refresh every minute during live games and every 10 minutes otherwise
- Settings for text size, time zone, team filter, highlight color, Back button,
  long team names, and showing the stream and time zone
- Touchscreen support: swipe to scroll, tap to switch screens
- Supports basalt, chalk, diorite, emery, flint and gabbro
