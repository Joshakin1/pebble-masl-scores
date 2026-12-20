// MASL Scores - phone-side component (PebbleKit JS)
// Fetches the MASL score ticker from DigitalShift, parses the HTML partial,
// and sends a compact list of games to the watch. Also fetches the division
// standings on request and runs the settings page.

var TEAMS = require('./teams');

var TICKER_URL = 'https://web.api.digitalshift.ca/partials/score-ticker';
// Standings table for the MASL division, as shown at
// maslsoccer.com/stats#/192/standings?render=division&division_id=50066
var STANDINGS_URL = 'https://web.api.digitalshift.ca/partials/stats/standings/table' +
                    '?division_id=50066&league_toggle=division';
// Public site token embedded in maslsoccer.com. If the app starts showing
// "Error 401/403", grab a fresh ticket from DevTools and paste it here.
var TICKET = 'sBo7AT5RH6DLyYeFtGiJvpXa_JsGl9LIj8dSnDZTEwj5gPgukowAIc9Swg-t9T6dgm0IUwtnCacatO0TAb05PNqb';

var MAX_GAMES = 30;
var LIVE_REFRESH_MS = 60 * 1000;      // while a game is in progress
var IDLE_REFRESH_MS = 10 * 60 * 1000; // otherwise

var MONTHS = ['January', 'February', 'March', 'April', 'May', 'June', 'July',
              'August', 'September', 'October', 'November', 'December'];

// localStorage key for the team filter: a JSON array of team names.
var FILTER_KEY = 'teamFilter';
// localStorage key for game times: 'eastern' (as listed), 'local' or 'home'.
var TIME_ZONE_KEY = 'timeZone';
// localStorage key for showing where games stream: '1' (default) or '0'.
var SHOW_STREAM_KEY = 'showStream';
// localStorage key for how the stream is written: 'name' (default, "Golazo")
// or 'code' (two letters, "GZ"), as on MASL Watchface.
var STREAM_FORMAT_KEY = 'streamFormat';
// localStorage key for showing the zone after start times: '1' (default) or '0'.
var SHOW_TIME_ZONE_KEY = 'showTimeZone';

// Each team's arena time zone: hours behind UTC in standard time, and the
// zone letter for the abbreviation ("C" -> "CST"/"CDT"). A home team that
// isn't listed keeps the Eastern time from the site.
var HOME_ZONES = {
  Ambush: [6, 'C'], Blast: [5, 'E'], Comets: [6, 'C'], Sockers: [8, 'P'],
  Spirits: [5, 'E'], Stars: [8, 'P'], Strykers: [8, 'P'], UCFC: [5, 'E'],
  Wave: [6, 'C']
};

var refreshTimer = null;

function loadTeamFilter() {
  try {
    return JSON.parse(localStorage.getItem(FILTER_KEY)) || [];
  } catch (e) {
    return [];
  }
}

function loadTimeZone() {
  return localStorage.getItem(TIME_ZONE_KEY) || 'eastern';
}

function loadShowStream() {
  return localStorage.getItem(SHOW_STREAM_KEY) !== '0';
}

function loadStreamFormat() {
  return localStorage.getItem(STREAM_FORMAT_KEY) || 'name';
}

function loadShowTimeZone() {
  return localStorage.getItem(SHOW_TIME_ZONE_KEY) !== '0';
}

// Keep games involving any of the given teams. An empty filter keeps all.
function filterGames(games, teams) {
  if (!teams.length) return games;
  return games.filter(function (g) {
    return teams.indexOf(g.away) !== -1 || teams.indexOf(g.home) !== -1;
  });
}

function decodeEntities(s) {
  return s.replace(/&amp;/g, '&').replace(/&#39;/g, "'").replace(/&quot;/g, '"')
          .replace(/&lt;/g, '<').replace(/&gt;/g, '>').replace(/&nbsp;/g, ' ');
}

function stripTags(s) {
  return decodeEntities(s.replace(/<[^>]*>/g, ' ')).replace(/\s+/g, ' ').trim();
}

// Remove characters used as separators in the watch message.
function clean(s) {
  return (s || '').replace(/[|\n]/g, ' ').trim();
}

function parseTeam(chunk) {
  var nameMatch = chunk.match(/<img[^>]*>([^<]*)/);
  var name = nameMatch ? decodeEntities(nameMatch[1]).trim() : '';
  if (!name) name = stripTags(chunk).split(' ')[0] || '?';
  // Scores aren't in the feed yet (preseason). Look for any element whose
  // class contains "score" followed by a number inside this team's block.
  var scoreMatch = chunk.match(/class="[^"]*score[^"]*"[^>]*>\s*(?:<[^>]*>\s*)*(\d+)/);
  return { name: name, score: scoreMatch ? scoreMatch[1] : null };
}

// Whether US daylight saving time is in effect on the given date: it runs
// from the second Sunday in March to the first Sunday in November. The site
// labels every time "EST", but games after the March change are assumed to
// be EDT.
function isDst(year, month, day) {
  var sunday = function (m, n) {
    var first = new Date(Date.UTC(year, m, 1)).getUTCDay();
    return 1 + (7 - first) % 7 + 7 * (n - 1);
  };
  return (month > 2 || (month === 2 && day >= sunday(2, 2))) &&
         (month < 10 || (month === 10 && day < sunday(10, 1)));
}

// "6:05pm" style, matching the site.
function formatTime(h, m) {
  return ((h + 11) % 12 + 1) + ':' + (m < 10 ? '0' : '') + m + (h < 12 ? 'am' : 'pm');
}

// The phone's short zone name ("CST"), or '' if the JS engine can't say.
function zoneName(d) {
  try {
    var m = d.toLocaleTimeString('en-US', { timeZoneName: 'short' }).match(/ ([A-Z]{2,5})$/);
    return m ? m[1] : '';
  } catch (e) {
    return '';
  }
}

// Turn an aria-label start ("November 27, 2026 at 6:05pm") from Eastern into
// a Date, or null if it doesn't parse.
function startTime(label) {
  var m = label.match(/^(\w+) (\d+), (\d{4}) at (\d{1,2}):(\d{2})\s*([ap]m)/i);
  var month = m ? MONTHS.indexOf(m[1]) : -1;
  if (month === -1) return null;
  var year = +m[3], day = +m[2];
  var hour = +m[4] % 12 + (/pm/i.test(m[6]) ? 12 : 0);
  var offset = isDst(year, month, day) ? 4 : 5;
  return new Date(Date.UTC(year, month, day, hour + offset, +m[5]));
}

// A date's calendar day in the phone's zone, as a number that sorts by day.
function dayNumber(d) {
  return d.getFullYear() * 10000 + (d.getMonth() + 1) * 100 + d.getDate();
}

// The row the schedule should open on: a game in progress, else the first
// game today (finished or not) or later, else the last game (the most recent
// final). Games are listed oldest first.
function startIndex(games, now) {
  var today = dayNumber(now || new Date());
  var i;
  for (i = 0; i < games.length; i++) if (games[i].live) return i;
  for (i = 0; i < games.length; i++) {
    if (games[i].day !== null && games[i].day >= today) return i;
  }
  return Math.max(games.length - 1, 0);
}

// Date and time of start in the home team's zone ("Nov 27 5:05pm CST"), or
// null if the team's zone isn't known.
function homeTime(start, team) {
  var zone = HOME_ZONES[team];
  if (!zone) return null;
  var dst = isDst(start.getUTCFullYear(), start.getUTCMonth(), start.getUTCDate());
  var d = new Date(start.getTime() - (zone[0] - (dst ? 1 : 0)) * 3600 * 1000);
  return { date: MONTHS[d.getUTCMonth()].slice(0, 3) + ' ' + d.getUTCDate(),
           time: formatTime(d.getUTCHours(), d.getUTCMinutes()) + ' ' + zone[1] +
                 (dst ? 'DT' : 'ST') };
}

// Where a game streams, from the address its "Watch Live" link points to:
// [address, name, two-letter code]. The codes match MASL Watchface.
var STREAMS = [
  [/golazo/i, 'Golazo', 'GZ'], [/yahoo\.com/i, 'Yahoo', 'Y!'], [/si\.com/i, 'SI', 'SI'],
  [/youtube\.com|youtu\.be/i, 'YouTube', 'YT'], [/maslplus/i, 'MASL+', 'M+'],
  [/national-?soccer-?network/i, 'NSN', 'NS'],
  [/paramountplus/i, 'Paramount+', 'P+'], [/fubo/i, 'FUBO', 'FB']
];

// Longest name guessed from an address; longer ones become 'Other' so the
// subtitle still fits on two lines.
var MAX_GUESSED_STREAM = 12;

// Name for a service not listed above, from its domain: "fubo.tv" -> "FUBO",
// "flosports.tv" -> "Flosports", "national-soccer-network.tv" -> "NSN",
// "paramountplus.com" -> "Paramount+". 'Other' when no short name comes out
// of it.
function guessStream(url) {
  var host = (url.match(/^[a-z]+:\/\/([^\/?#:]+)/i) || [])[1] || '';
  var labels = host.toLowerCase().split('.');
  var main = labels.length > 1 ? labels[labels.length - 2] : '';
  if (!/^[a-z0-9-]+$/.test(main) || !/[a-z]/.test(main)) return 'Other';
  // A trailing "plus" is written "+", as the services brand it.
  var plus = main.match(/^(.{2,}?)-?plus$/);
  var base = plus ? plus[1] : main;
  var suffix = plus ? '+' : '';
  var words = base.split('-').filter(Boolean);
  var name = base.length <= 4 ? base.toUpperCase() :
    words.map(function (w) { return w.charAt(0).toUpperCase() + w.slice(1); }).join(' ');
  if ((name + suffix).length > MAX_GUESSED_STREAM && words.length > 1) {
    name = words.map(function (w) { return w.charAt(0); }).join('').toUpperCase();
  }
  name += suffix;
  return name.length > MAX_GUESSED_STREAM ? 'Other' : name;
}

// Two-letter code for a service not listed above: the first two letters of
// its domain, "espn.com" -> "ES". 'Other' when the address has no domain.
function guessStreamCode(url) {
  var host = (url.match(/^[a-z]+:\/\/([^\/?#:]+)/i) || [])[1] || '';
  var labels = host.toLowerCase().replace(/^www\./, '').split('.');
  var main = (labels.length > 1 ? labels[labels.length - 2] : '').replace(/[^a-z0-9]/g, '');
  return main.length >= 2 ? main.slice(0, 2).toUpperCase() : 'Other';
}

// Short name of the game's stream, or its two-letter code when format is
// 'code'. '' when there's no Watch Live link (finished games drop it).
function streamName(chunk, format) {
  var link = chunk.match(/<a href="([^"]+)"[^>]*>\s*Watch Live/i);
  if (!link) return '';
  var code = format === 'code';
  for (var i = 0; i < STREAMS.length; i++) {
    if (STREAMS[i][0].test(link[1])) return STREAMS[i][code ? 2 : 1];
  }
  return code ? guessStreamCode(link[1]) : guessStream(link[1]);
}

// timeZone: 'eastern' keeps the site's times; 'local' converts scheduled
// start times to the phone's zone and 'home' to the home team's.
// showStream adds where the game streams ("on Golazo") and showTimeZone the
// zone after start times ("7:05pm EST"); both default to true. streamFormat
// 'code' writes the stream as two letters ("on GZ") instead of its name.
function parseTicker(html, timeZone, showStream, showTimeZone, streamFormat) {
  var games = [];
  var items = html.split('<li class="item"');
  for (var i = 1; i < items.length && games.length < MAX_GAMES; i++) {
    var c = items[i];

    var label = (c.match(/aria-label="([^"]*)"/) || [])[1] || '';
    var dm = label.match(/^(\w+) (\d+), (\d{4}) at /);
    var date = dm ? dm[1].slice(0, 3) + ' ' + dm[2] : '';
    // The phone's calendar day the game starts on, for picking where the
    // list opens. Falls back to the listed (Eastern) date.
    var startsAt = startTime(label);
    var day = startsAt ? dayNumber(startsAt) :
      (dm && MONTHS.indexOf(dm[1]) !== -1 ?
        dayNumber(new Date(+dm[3], MONTHS.indexOf(dm[1]), +dm[2])) : null);

    // Split on the exact class "team" (not "team-area" / "teams").
    var teamChunks = c.split('<div class="team"').slice(1, 3);
    if (teamChunks.length < 2) continue;
    // Each chunk should stop before the status block.
    teamChunks[1] = teamChunks[1].split('<div class="status')[0];
    var away = parseTeam(teamChunks[0]);
    var home = parseTeam(teamChunks[1]);

    var statusMatch = c.match(/<div class="status[^"]*"[^>]*>([\s\S]*?)<\/div>/);
    var status = statusMatch ? stripTags(statusMatch[1]) : '';
    var scheduled = /^\d{1,2}:\d{2}\s*[ap]m/i.test(status);
    var isFinal = /final/i.test(status);
    var live = !scheduled && !isFinal && status.length > 0;

    var start = scheduled && timeZone !== 'eastern' ? startTime(label) : null;
    if (start && timeZone === 'local') {
      date = MONTHS[start.getMonth()].slice(0, 3) + ' ' + start.getDate();
      var zone = zoneName(start);
      status = formatTime(start.getHours(), start.getMinutes()) + (zone ? ' ' + zone : '');
    } else if (start && timeZone === 'home') {
      var atHome = homeTime(start, clean(home.name));
      if (atHome) {
        date = atHome.date;
        status = atHome.time;
      }
    }

    if (scheduled && showTimeZone === false) status = status.replace(/\s+[A-Z]{2,5}$/, '');

    var stream = isFinal || showStream === false ? '' : streamName(c, streamFormat);
    var subtitle = (live ? 'LIVE ' : '') + (date ? date + ' ' : '') + status +
                   (stream ? ' on ' + stream : '');

    games.push({
      away: clean(away.name), awayScore: away.score || '',
      home: clean(home.name), homeScore: home.score || '',
      subtitle: clean(subtitle), live: live, day: day
    });
  }
  return games;
}

// The partial renders the table twice (screen and print); use the first.
// Columns are found by header text, so reordering on the site doesn't matter.
function parseStandings(html) {
  var table = (html.split('<table')[1] || '').split('</table>')[0];
  var headers = (table.match(/<th[^>]*>[\s\S]*?<\/th>/g) || []).map(stripTags);
  var col = function (name) { return headers.indexOf(name); };
  var rankCol = col('Rk'), teamCol = col('Team'), gpCol = col('GP'), wCol = col('W'),
      lCol = col('L'), otCol = col('OT'), ptsCol = col('Pts'), rwCol = col('RW'),
      diffCol = col('Diff');
  if (teamCol === -1 || ptsCol === -1) return [];

  var body = table.split('<tbody')[1] || '';
  var rows = [];
  body.split('<tr').slice(1).forEach(function (tr) {
    var cells = tr.split('<td').slice(1).map(function (c) {
      return c.replace(/^[^>]*>/, '');
    });
    if (cells.length <= ptsCol) return;
    // The team cell has the full name ("St. Louis Ambush") for wide screens
    // and the short name ("Ambush") in span.p; use the short one.
    var shortName = cells[teamCol].match(/<span class="p">([\s\S]*?)<\/span>/);
    var text = function (i) { return i === -1 ? '' : clean(stripTags(cells[i])); };
    rows.push({
      rank: rankCol === -1 ? String(rows.length + 1) : text(rankCol),
      team: clean(stripTags(shortName ? shortName[1] : cells[teamCol])),
      gp: text(gpCol), w: text(wCol), l: text(lCol), ot: text(otCol), pts: text(ptsCol),
      // The main tiebreakers after points (head-to-head is skipped).
      rw: text(rwCol), diff: text(diffCol)
    });
  });
  return rows;
}

function sendStatus(text) {
  Pebble.sendAppMessage({ Status: text }, null, function () {
    console.log('Failed to send status');
  });
}

function scheduleRefresh(anyLive) {
  if (refreshTimer) clearTimeout(refreshTimer);
  refreshTimer = setTimeout(function () { fetchScores(false); },
                            anyLive ? LIVE_REFRESH_MS : IDLE_REFRESH_MS);
}

// GET a DigitalShift partial and pass its HTML content to onContent, or a
// short error message for the watch to onError.
function getPartial(url, onContent, onError) {
  var xhr = new XMLHttpRequest();
  xhr.open('GET', url, true);
  xhr.setRequestHeader('Accept', 'application/json, text/plain, */*');
  xhr.setRequestHeader('Authorization', 'ticket="' + TICKET + '"');
  // Some environments ignore these; harmless if so.
  try {
    xhr.setRequestHeader('Origin', 'https://www.maslsoccer.com');
    xhr.setRequestHeader('Referer', 'https://www.maslsoccer.com/');
  } catch (e) { /* ignored */ }
  xhr.timeout = 15000;

  xhr.onload = function () {
    if (xhr.status !== 200) {
      onError('Error ' + xhr.status);
      return;
    }
    var content;
    try {
      content = JSON.parse(xhr.responseText).content || '';
    } catch (e) {
      console.log('Bad response from ' + url + ': ' + e);
      onError('Could not read data');
      return;
    }
    onContent(content);
  };
  xhr.onerror = function () { onError('No connection'); };
  xhr.ontimeout = function () { onError('Timed out'); };
  xhr.send();
}

// jump: also tell the watch which game to open on (when the app starts or
// the settings change), so timed and manual refreshes keep the user's place.
function fetchScores(jump) {
  getPartial(TICKER_URL, function (html) {
    var games;
    try {
      games = parseTicker(html, loadTimeZone(), loadShowStream(), loadShowTimeZone(),
                           loadStreamFormat());
    } catch (e) {
      console.log('Parse error: ' + e);
      sendStatus('Could not read scores');
      scheduleRefresh(false);
      return;
    }
    if (games.length === 0) {
      sendStatus('No games listed');
      scheduleRefresh(false);
      return;
    }
    games = filterGames(games, loadTeamFilter());
    if (games.length === 0) {
      sendStatus('No games for your teams');
      scheduleRefresh(false);
      return;
    }
    // One game per line: away|awayScore|home|homeScore|subtitle
    var payload = games.map(function (g) {
      return [g.away, g.awayScore, g.home, g.homeScore, g.subtitle].join('|');
    }).join('\n');
    var message = { Games: payload };
    if (jump === true) message.StartGame = startIndex(games);
    Pebble.sendAppMessage(message, null, function () {
      console.log('Failed to send games');
    });
    scheduleRefresh(games.some(function (g) { return g.live; }));
  }, function (message) {
    sendStatus(message);
    scheduleRefresh(false);
  });
}

function sendStandingsStatus(text) {
  Pebble.sendAppMessage({ StandingsStatus: text }, null, function () {
    console.log('Failed to send standings status');
  });
}

// Fetched only when the watch opens the standings screen.
function fetchStandings() {
  getPartial(STANDINGS_URL, function (html) {
    var rows;
    try {
      rows = parseStandings(html);
    } catch (e) {
      console.log('Standings parse error: ' + e);
      sendStandingsStatus('Could not read standings');
      return;
    }
    if (rows.length === 0) {
      sendStandingsStatus('No standings listed');
      return;
    }
    // One team per line: rank|team|gp|w|l|ot|pts|rw|diff
    var payload = rows.map(function (r) {
      return [r.rank, r.team, r.gp, r.w, r.l, r.ot, r.pts, r.rw, r.diff].join('|');
    }).join('\n');
    Pebble.sendAppMessage({ Standings: payload }, null, function () {
      console.log('Failed to send standings');
    });
  }, sendStandingsStatus);
}

if (typeof Pebble !== 'undefined') {
  var Clay = require('@rebble/clay');
  // Events are handled here so the team filter can stay on the phone; only
  // the highlight color, text size, Back button and long-name choices go to
  // the watch.
  var clay = new Clay(require('./config'), null, { autoHandleEvents: false });

  Pebble.addEventListener('ready', function () { fetchScores(true); });
  Pebble.addEventListener('appmessage', function (e) {
    if (e.payload && e.payload.Refresh) fetchScores(false);
    if (e.payload && e.payload.GetStandings) fetchStandings();
  });

  Pebble.addEventListener('showConfiguration', function () {
    Pebble.openURL(clay.generateUrl());
  });

  Pebble.addEventListener('webviewclosed', function (e) {
    if (!e || !e.response) return;
    var settings = clay.getSettings(e.response, false);

    var checked = (settings.FilterTeams && settings.FilterTeams.value) || [];
    var teams = TEAMS.filter(function (t, i) { return checked[i]; });
    localStorage.setItem(FILTER_KEY, JSON.stringify(teams));

    if (settings.TimeZone) localStorage.setItem(TIME_ZONE_KEY, settings.TimeZone.value);
    if (settings.ShowTimeZone) {
      localStorage.setItem(SHOW_TIME_ZONE_KEY, settings.ShowTimeZone.value ? '1' : '0');
    }
    if (settings.ShowStream) {
      localStorage.setItem(SHOW_STREAM_KEY, settings.ShowStream.value ? '1' : '0');
    }
    if (settings.StreamFormat) {
      localStorage.setItem(STREAM_FORMAT_KEY, settings.StreamFormat.value);
    }

    var appearance = {};
    if (settings.HighlightColor) appearance.HighlightColor = settings.HighlightColor.value;
    if (settings.TextSize) appearance.TextSize = parseInt(settings.TextSize.value, 10) || 0;
    if (settings.BackButton) appearance.BackButton = parseInt(settings.BackButton.value, 10) || 0;
    if (settings.LongNames) appearance.LongNames = parseInt(settings.LongNames.value, 10) || 0;
    if (Object.keys(appearance).length) {
      Pebble.sendAppMessage(appearance, null, function () {
        console.log('Failed to send appearance settings');
      });
    }
    fetchScores(true);
  });
}

// Exported only so the parser can be tested outside the watch environment.
if (typeof module !== 'undefined' && typeof Pebble === 'undefined') {
  module.exports = { parseTicker: parseTicker, filterGames: filterGames,
                     parseStandings: parseStandings, startIndex: startIndex };
}
