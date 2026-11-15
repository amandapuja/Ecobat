/**
 * ECOBAT Smart AI BMS - Real-Time Telemetry & Arduino Gateway API
 * Endpoint: POST & GET /api/telemetry
 * Allows Arduino, ESP32, ESP8266, Raspberry Pi, or external sensors to:
 * 1. POST battery telemetry (voltage, current, temperature, soc, cells) to the dashboard.
 * 2. GET pending commands (fan_pwm, contactor state, estop) set from the web dashboard.
 */

// Global in-memory cache for the serverless instance
let latestTelemetry = {
  voltage: 350.2,
  current: -45.1,
  temperature: 29.4,
  soc: 64.5,
  soh: 97.8,
  contactor: "CLOSED",
  cooling_fan_pwm: 35,
  current_limit: 90,
  estop: false,
  cells: [3.65, 3.64, 3.65, 3.66, 3.64, 3.65, 3.65, 3.64, 3.65, 3.65, 3.64, 3.66, 3.65, 3.64, 3.65, 3.65],
  source: "default",
  updated_at: Date.now()
};

let latestCommand = {
  fan_pwm: 35,
  contactor: "CLOSED",
  current_limit: 90,
  estop: false,
  updated_at: Date.now()
};

export default async function handler(req, res) {
  // Enable CORS for Arduino, ESP32, and browser fetch
  res.setHeader('Access-Control-Allow-Origin', '*');
  res.setHeader('Access-Control-Allow-Methods', 'GET, POST, OPTIONS');
  res.setHeader('Access-Control-Allow-Headers', 'Content-Type, Authorization');

  if (req.method === 'OPTIONS') {
    return res.status(200).end();
  }

  // GET: Fetch current telemetry and commands
  if (req.method === 'GET') {
    return res.status(200).json({
      ok: true,
      telemetry: latestTelemetry,
      command: latestCommand,
      server_time: Date.now(),
      endpoints: {
        post_telemetry: "POST /api/telemetry (Body: { voltage, current, temperature, soc, cells, contactor })",
        get_telemetry: "GET /api/telemetry"
      }
    });
  }

  // POST: Receive telemetry from Arduino OR command from Dashboard
  if (req.method === 'POST') {
    try {
      const body = typeof req.body === 'string' ? JSON.parse(req.body || '{}') : (req.body || {});

      // 1. Check if updating telemetry from Arduino / ESP32
      if (
        body.voltage !== undefined ||
        body.current !== undefined ||
        body.temperature !== undefined ||
        body.temp !== undefined ||
        body.soc !== undefined ||
        body.cells !== undefined
      ) {
        latestTelemetry = {
          ...latestTelemetry,
          voltage: body.voltage !== undefined ? Number(body.voltage) : latestTelemetry.voltage,
          current: body.current !== undefined ? Number(body.current) : latestTelemetry.current,
          temperature: body.temperature !== undefined ? Number(body.temperature) : (body.temp !== undefined ? Number(body.temp) : latestTelemetry.temperature),
          soc: body.soc !== undefined ? Number(body.soc) : latestTelemetry.soc,
          soh: body.soh !== undefined ? Number(body.soh) : latestTelemetry.soh,
          contactor: body.contactor !== undefined ? String(body.contactor) : latestTelemetry.contactor,
          cooling_fan_pwm: body.fan_pwm !== undefined ? Number(body.fan_pwm) : (body.cooling_fan_pwm !== undefined ? Number(body.cooling_fan_pwm) : latestTelemetry.cooling_fan_pwm),
          current_limit: body.current_limit !== undefined ? Number(body.current_limit) : latestTelemetry.current_limit,
          estop: body.estop !== undefined ? Boolean(body.estop) : latestTelemetry.estop,
          cells: Array.isArray(body.cells) ? body.cells.map(Number) : latestTelemetry.cells,
          source: body.source || "arduino_rest",
          updated_at: Date.now()
        };

        // Return latest actuator command to Arduino in the response
        return res.status(200).json({
          ok: true,
          status: "telemetry_received",
          updated_at: latestTelemetry.updated_at,
          command: latestCommand
        });
      }

      // 2. Check if updating command from Dashboard (e.g. Set Fan, Contactor, Estop)
      if (
        body.fan_pwm !== undefined ||
        body.cooling_fan_pwm !== undefined ||
        body.set_contactor !== undefined ||
        body.contactor !== undefined ||
        body.current_limit !== undefined ||
        body.estop !== undefined
      ) {
        if (body.fan_pwm !== undefined) latestCommand.fan_pwm = Number(body.fan_pwm);
        if (body.cooling_fan_pwm !== undefined) latestCommand.fan_pwm = Number(body.cooling_fan_pwm);
        if (body.contactor !== undefined) latestCommand.contactor = String(body.contactor);
        if (body.set_contactor !== undefined) latestCommand.contactor = String(body.set_contactor);
        if (body.current_limit !== undefined) latestCommand.current_limit = Number(body.current_limit);
        if (body.estop !== undefined) latestCommand.estop = Boolean(body.estop);
        latestCommand.updated_at = Date.now();

        return res.status(200).json({
          ok: true,
          status: "command_updated",
          command: latestCommand
        });
      }

      return res.status(200).json({
        ok: true,
        message: "Payload received with no state changes",
        telemetry: latestTelemetry,
        command: latestCommand
      });
    } catch (err) {
      return res.status(400).json({
        ok: false,
        error: err.message || "Invalid JSON payload"
      });
    }
  }

  return res.status(405).json({ ok: false, error: "Method not allowed" });
}

