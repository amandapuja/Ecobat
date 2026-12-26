# Ecobat

## EcoBot

The Vercel function at /api/agent uses Gemini Flash Lite via the Vercel AI Gateway with the team's managed identity. Complete Vercel customer verification if the gateway requires it. Alternatively set GEMINI_API_KEY in Vercel Production for direct Google access, then redeploy. GEMINI_MODEL optionally overrides the unprefixed Google model ID. Never place keys in HTML, client scripts, source control, or chat. Use provider-side quotas. The per-instance request limiter does not enforce a global budget.

Responses identify Gemini or local help in the provider field. When the provider is unavailable, the four quick prompts and basic measurement queries use clearly labeled local help. The model has no actuator tools. Chat sends the question, last accepted question and a numeric snapshot, without journal records.

## Data

The browser stores up to 1,000 visible, running dashboard samples per origin in IndexedDB. The history menu filters and exports these samples. Users can clear them locally. Browser profiles do not sync.

GET /api/telemetry reads the latest sample. In demo mode anonymous sensor samples are marked demo_wifi and expire in 15 seconds. They are untrusted. Never use this public demo for operational decisions. Remote commands require a server-side ECOBAT_DEVICE_TOKEN and matching Authorization Bearer header. Setting this variable also disables anonymous sensor writes. Use a TLS-verifying client before provisioning a token. Do not put credentials in example firmware. The public dashboard only controls local simulations or connected USB devices.

To share the latest sample across instances, configure UPSTASH_REDIS_REST_URL and UPSTASH_REDIS_REST_TOKEN in Vercel and redeploy. Without them the endpoint reports memory and has no cross-instance persistence. Device commands are transient and not written to Redis.

## Checks

Run node --test checks.test.mjs in a local environment with no device or database credentials. Verify the deployed chat with a sample question about Ecobat and an unrelated question. For a successful live model test the provider must be Gemini.
