// Settings page, built by Clay (https://github.com/pebble-dev/clay).

var TEAMS = require('./teams');

module.exports = [
  { type: 'heading', defaultValue: 'MASL Scores' },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Appearance' },
      {
        type: 'select',
        messageKey: 'TextSize',
        label: 'Text size',
        description: 'Bigger text makes rows taller, so fewer fit on screen.',
        defaultValue: '0',
        options: [
          { label: 'Default', value: '0' },
          { label: 'Larger', value: '1' },
          { label: 'Jumbo', value: '2' }
        ]
      },
      {
        type: 'color',
        capabilities: ['COLOR'],
        messageKey: 'HighlightColor',
        label: 'Selected row color',
        defaultValue: '55AAFF',
        sunlight: false
      },
      {
        type: 'select',
        messageKey: 'LongNames',
        label: "Team names that don't fit",
        description: 'Only happens with Larger or Jumbo text on smaller screens.',
        defaultValue: '0',
        options: [
          { label: 'Hide the logo, then use smaller text', value: '0' },
          { label: 'Keep the logo and abbreviate (STL)', value: '1' },
          { label: 'Hide the logo, then cut off with "..."', value: '2' }
        ]
      }
    ]
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Buttons' },
      {
        type: 'select',
        messageKey: 'BackButton',
        label: 'Back button',
        description: 'Applies after you switch screens with Select.',
        defaultValue: '0',
        options: [
          { label: 'Always exit the app', value: '0' },
          { label: 'Go back to the previous screen', value: '1' }
        ]
      }
    ]
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Game times' },
      {
        type: 'select',
        messageKey: 'TimeZone',
        label: 'Show start times in',
        defaultValue: 'eastern',
        options: [
          { label: 'Eastern (as listed)', value: 'eastern' },
          { label: 'My time zone', value: 'local' },
          { label: "Home team's time zone", value: 'home' }
        ]
      },
      {
        type: 'toggle',
        messageKey: 'ShowTimeZone',
        label: 'Show the time zone',
        description: 'Turn off to show "7:05pm" instead of "7:05pm EST".',
        defaultValue: true
      },
      {
        type: 'toggle',
        messageKey: 'ShowStream',
        label: 'Show where games stream',
        description: 'Adds the service to upcoming and live games, e.g. "7:05pm EST on Golazo".',
        defaultValue: true
      },
      {
        type: 'select',
        messageKey: 'StreamFormat',
        label: 'Write the service as',
        description: 'Two letters save room on small screens: GZ Golazo, Y! Yahoo, SI, ' +
                     'YT YouTube, M+ MASL+, NS National Soccer Network, P+ Paramount+, ' +
                     'FB Fubo. Others use the first two letters of the website.',
        defaultValue: 'name',
        options: [
          { label: 'Its name ("on Golazo")', value: 'name' },
          { label: 'Two letters ("on GZ")', value: 'code' }
        ]
      }
    ]
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Teams' },
      {
        type: 'checkboxgroup',
        messageKey: 'FilterTeams',
        label: 'Only show games for',
        defaultValue: TEAMS.map(function () { return false; }),
        options: TEAMS
      },
      { type: 'text', defaultValue: 'Leave every team unchecked to show all games.' }
    ]
  },
  { type: 'submit', defaultValue: 'Save' }
];
