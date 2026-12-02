# Dashboard preview

This folder contains a static mock-up of the dashboard with simulated data. It
does not connect to the ESP32; it is only for visual review and screenshots.

Open `index.html` in a browser:

```bash
open docs/preview/index.html          # macOS
xdg-open docs/preview/index.html      # Linux
```

The tabs are clickable, the values animate, and the DTC clear dialog works in the
mock-up. The real dashboard is served by the ESP32 at `http://192.168.4.1`.

Files:

- `index.html` - copy of the real dashboard layout
- `style.css` - copy of the real dashboard styles
- `app.js` - mock data and interactions (no WebSocket)
- `overview.jpg`, `engine.jpg`, `dtcs.jpg`, `diagnostics.jpg` - screenshots
  generated from the mock-up
