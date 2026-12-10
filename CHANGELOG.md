# Changelog

This file holds the current app store description and the patch notes for
each release, newest first.

For each release:

1. Set `version` in `package.json`.
2. Add a section under [Releases](#releases) with the version and date, and
   the changes under **Added**, **Changed** or **Fixed**. Paste those notes
   into the store's release notes.
3. If the release changes something the description mentions, update the
   [Store description](#store-description) and paste it into the listing.

## Store description

The text in the app store listing, ready to paste.

---

**MASL Scores**

Major Arena Soccer League scores, schedule and standings on your wrist.

**Schedule and scores**
- Up to 30 recent and upcoming games, with team logos on color watches
- Live games show LIVE with the current period (including overtime). Finished
  games show the final score.
- Upcoming games show the start time and where to watch: Golazo, Yahoo, SI,
  YouTube, MASL+ or NSN
- Updates every minute while a game is live, and every 10 minutes otherwise

**Standings**
- Division standings with points, games played, W-L-OT, regulation wins and
  goal differential
- Lists the tiebreak order: Pts > RW > W > H2H > GD > GF > GA

**Controls**
- Select switches between the schedule and the standings
- Long-press Select refreshes
- On touchscreen watches, swipe to scroll and tap to switch screens

**Settings** (gear icon in the Pebble app)
- Text size: Default, Larger or Jumbo
- Start times in Eastern, your own time zone, or the home arena's time zone
- Show only the teams you pick
- Highlight color, Back button behavior, and whether to show the stream and
  time zone
- What to do with long team names: shrink them, abbreviate them (STL, BAL,
  SDS…), or cut them off

**What it uses**
- **Internet, through your phone:** the app downloads the scores and standings
  shown on maslsoccer.com. It doesn't connect to anything else.
- **Settings stored on your phone and watch:** your team filter and display
  choices stay on your devices.
- It doesn't use your location, contacts, health data or a Pebble account, and
  it doesn't collect or send any information about you.
- The time zone setting reads your phone's clock only to convert start times.

**Looking for a watchface?** Try the companion MASL Watchface, which shows your
favorite team's logo on the watch face:
https://apps.repebble.com/5a81db53e3ec415793d6cc70

*Unofficial fan app. Not affiliated with or endorsed by the Major Arena Soccer
League.*

---

## Releases

### 1.0.0 (not yet released)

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
