/**
 * PlantCare ("Roślinkowiec") Custom Lovelace Card for Home Assistant
 *
 * Zero-dependency Web Component tailored for BTHome v2 smart planter sensors:
 *  - Soil moisture (%) with animated moisture bar & watering threshold marker
 *  - Air temperature (°C)
 *  - Air humidity (%)
 *  - Battery (%) with dynamic SVG battery indicator
 *  - Optional illuminance (lx)
 *
 * Compatible with Home Assistant Sections view (getGridOptions + UI entity pickers).
 */

class PlanterCard extends HTMLElement {
  constructor() {
    super();
    this.attachShadow({ mode: "open" });
    this._config = null;
    this._hass = null;
    this._lastSignature = null;
  }

  static getConfigForm() {
    return {
      schema: [
        { name: "name", selector: { text: {} } },
        {
          name: "species",
          selector: { text: {} },
        },
        {
          name: "moisture_entity",
          required: true,
          selector: { entity: { domain: "sensor" } },
        },
        {
          name: "temperature_entity",
          selector: { entity: { domain: "sensor" } },
        },
        {
          name: "humidity_entity",
          selector: { entity: { domain: "sensor" } },
        },
        {
          name: "battery_entity",
          selector: { entity: { domain: "sensor" } },
        },
        {
          name: "illuminance_entity",
          selector: { entity: { domain: "sensor" } },
        },
        {
          type: "grid",
          name: "",
          schema: [
            {
              name: "soil_min",
              selector: { number: { min: 5, max: 90, step: 1, unit_of_measurement: "%" } },
            },
            {
              name: "soil_max",
              selector: { number: { min: 20, max: 100, step: 1, unit_of_measurement: "%" } },
            },
          ],
        },
      ],
      computeLabel: (schema) => {
        const labels = {
          name: "Nazwa rośliny",
          species: "Podpis / gatunek (opcjonalnie)",
          moisture_entity: "Encja: Wilgotność gleby",
          temperature_entity: "Encja: Temperatura powietrza",
          humidity_entity: "Encja: Wilgotność powietrza",
          battery_entity: "Encja: Bateria",
          illuminance_entity: "Encja: Światło (opcjonalnie)",
          soil_min: "Próg podlewania (min %)",
          soil_max: "Próg mokrej gleby (max %)",
        };
        return labels[schema.name] || schema.name;
      },
    };
  }

  static getStubConfig() {
    return {
      name: "Planter",
      species: "Inteligentna doniczka",
      moisture_entity: "sensor.plnt_b342_moisture",
      temperature_entity: "sensor.plnt_b342_temperature",
      humidity_entity: "sensor.plnt_b342_humidity",
      battery_entity: "sensor.plnt_b342_battery",
      soil_min: 35,
      soil_max: 85,
    };
  }

  setConfig(config) {
    if (!config || !config.moisture_entity) {
      throw new Error("Wymagana jest konfiguracja encji 'moisture_entity' (wilgotność gleby).");
    }
    this._config = {
      name: "Planter",
      species: "",
      soil_min: 35,
      soil_max: 85,
      battery_low: 20,
      ...config,
    };
    this._lastSignature = null;
    if (this._hass) {
      this._render();
    }
  }

  set hass(hass) {
    this._hass = hass;
    if (!this._config) return;

    const sig = this._computeSignature();
    if (sig !== this._lastSignature) {
      this._lastSignature = sig;
      this._render();
    }
  }

  getCardSize() {
    return 3;
  }

  getGridOptions() {
    return {
      rows: 3,
      columns: 12,
      min_rows: 3,
      min_columns: 6,
    };
  }

  _getEntityState(entityId) {
    if (!entityId || !this._hass || !this._hass.states) {
      return { exists: false, available: false, raw: null, num: NaN, unit: "" };
    }
    const obj = this._hass.states[entityId];
    if (!obj) {
      return { exists: true, available: false, raw: null, num: NaN, unit: "" };
    }
    const raw = obj.state;
    const available = raw !== "unavailable" && raw !== "unknown" && raw !== null && raw !== "";
    const num = available ? Number.parseFloat(raw) : NaN;
    const unit = obj.attributes?.unit_of_measurement || "";
    return { exists: true, available, raw, num, unit, obj };
  }

  _computeSignature() {
    const ids = [
      this._config.moisture_entity,
      this._config.temperature_entity,
      this._config.humidity_entity,
      this._config.battery_entity,
      this._config.illuminance_entity,
    ];
    return ids
      .map((id) => {
        if (!id || !this._hass?.states?.[id]) return "-";
        const s = this._hass.states[id];
        return `${s.state}|${s.last_updated}`;
      })
      .join(";");
  }

  _openMoreInfo(entityId) {
    if (!entityId) return;
    this.dispatchEvent(
      new CustomEvent("hass-more-info", {
        bubbles: true,
        composed: true,
        detail: { entityId },
      })
    );
  }

  _escapeHtml(str) {
    return String(str ?? "")
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;");
  }

  _formatNumber(num, decimals = 1) {
    if (!Number.isFinite(num)) return "--";
    return Number.isInteger(num) && decimals === 0
      ? String(num)
      : num.toFixed(decimals).replace(".", ",");
  }

  _computeStatus(soil, bat) {
    const soilMin = Number(this._config.soil_min ?? 35);
    const soilMax = Number(this._config.soil_max ?? 85);
    const batLow = Number(this._config.battery_low ?? 20);

    if (!soil.available || !Number.isFinite(soil.num)) {
      return {
        label: "Niedostępny",
        accent: "#9e9e9e",
        leafMain: "#757575",
        leafLight: "#9e9e9e",
        droop: false,
        offline: true,
      };
    }

    if (bat.available && Number.isFinite(bat.num) && bat.num <= batLow) {
      return {
        label: "Niska bateria",
        accent: "#ef5350",
        leafMain: soil.num < soilMin ? "#e57373" : "#81c784",
        leafLight: soil.num < soilMin ? "#ef9a9a" : "#a5d6a7",
        droop: soil.num < soilMin,
        offline: false,
      };
    }

    if (soil.num < soilMin) {
      const critical = soil.num < Math.max(10, soilMin - 12);
      return {
        label: critical ? "Pilnie podlej" : "Sucha gleba",
        accent: critical ? "#ef5350" : "#ffa726",
        leafMain: critical ? "#d97b59" : "#c8b34b",
        leafLight: critical ? "#ec9c7c" : "#dfd07a",
        droop: true,
        offline: false,
      };
    }

    if (soil.num > soilMax) {
      return {
        label: "Bardzo mokro",
        accent: "#29b6f6",
        leafMain: "#4db6ac",
        leafLight: "#80cbc4",
        droop: false,
        offline: false,
      };
    }

    return {
      label: "Optymalnie",
      accent: "#66bb6a",
      leafMain: "#43a047",
      leafLight: "#81c784",
      droop: false,
      offline: false,
    };
  }

  _renderPlantSvg(status, soilPct) {
    const pct = Number.isFinite(soilPct) ? Math.max(0, Math.min(100, soilPct)) : 0;
    // Pot interior fill (y from 73 down to 92)
    const maxFillH = 17;
    const fillH = Math.round((pct / 100) * maxFillH);
    const fillY = 91 - fillH;
    const leafTransform = status.droop ? "translate(0, 3) scale(1, 0.92)" : "";

    return `
      <svg class="plant-svg" viewBox="0 0 96 100" aria-hidden="true">
        <defs>
          <linearGradient id="potGrad" x1="0" y1="0" x2="1" y2="1">
            <stop offset="0%" stop-color="#c67b5c" />
            <stop offset="100%" stop-color="#965339" />
          </linearGradient>
          <linearGradient id="waterGrad" x1="0" y1="0" x2="0" y2="1">
            <stop offset="0%" stop-color="${status.accent}" stop-opacity="0.95" />
            <stop offset="100%" stop-color="${status.accent}" stop-opacity="0.55" />
          </linearGradient>
          <clipPath id="potWindow">
            <rect x="33" y="73" width="30" height="18" rx="4" />
          </clipPath>
        </defs>

        <!-- Subtle ambient glow behind leaves -->
        <circle cx="48" cy="36" r="24" fill="${status.accent}" opacity="${status.offline ? "0.06" : "0.14"}" />

        <!-- Leaves & Stem -->
        <g transform="${leafTransform}" style="transition: transform 0.35s ease;">
          <!-- Stem -->
          <path d="M48 64 C48 52, 48 44, 48 28" stroke="${status.leafMain}" stroke-width="3.6" stroke-linecap="round" fill="none" />

          <!-- Left Leaf -->
          <path d="M47 47 C32 45, 22 36, 22 25 C34 25, 44 33, 47 45 Z" fill="${status.leafMain}" />
          <path d="M46 46 C37 40, 30 33, 25 27" stroke="${status.leafLight}" stroke-width="1.4" stroke-linecap="round" fill="none" opacity="0.7" />

          <!-- Right Leaf -->
          <path d="M49 43 C64 41, 74 32, 74 21 C62 21, 52 29, 49 41 Z" fill="${status.leafLight}" />
          <path d="M50 42 C59 36, 66 29, 71 23" stroke="#ffffff" stroke-width="1.2" stroke-linecap="round" fill="none" opacity="0.45" />

          <!-- Center Sprout / Blossom -->
          <path d="M48 31 C42 22, 43 13, 48 9 C53 13, 54 22, 48 31 Z" fill="${status.leafMain}" />
          <circle cx="48" cy="18" r="2.2" fill="${status.leafLight}" opacity="0.9" />
        </g>

        <!-- Pot Rim -->
        <rect x="21" y="60" width="54" height="9" rx="4.5" fill="#d4896a" />
        <!-- Pot Body -->
        <path d="M25 69 L71 69 L65 93 C64.4 95.3 62.4 97 60 97 L36 97 C33.6 97 31.6 95.3 31 93 Z" fill="url(#potGrad)" />

        <!-- Embedded Moisture Window inside Pot -->
        <rect x="33" y="73" width="30" height="18" rx="4" fill="rgba(0,0,0,0.34)" />
        <g clip-path="url(#potWindow)">
          <rect x="33" y="${fillY}" width="30" height="${fillH + 2}" fill="url(#waterGrad)" />
        </g>
        <rect x="33" y="73" width="30" height="18" rx="4" fill="none" stroke="rgba(255,255,255,0.16)" stroke-width="1" />
      </svg>
    `;
  }

  _renderBatteryBadge(bat) {
    if (!this._config.battery_entity) return "";

    const pct = bat.available && Number.isFinite(bat.num) ? Math.max(0, Math.min(100, Math.round(bat.num))) : null;
    const batLow = Number(this._config.battery_low ?? 20);
    let color = "#9e9e9e";
    if (pct !== null) {
      if (pct <= batLow) color = "#ef5350";
      else if (pct <= 40) color = "#ffa726";
      else color = "#66bb6a";
    }
    const fillW = pct !== null ? Math.max(1.5, Math.round((pct / 100) * 14)) : 0;
    const text = pct !== null ? `${pct}%` : "--";
    const pulseClass = pct !== null && pct <= batLow ? "bat-low" : "";

    return `
      <button class="bat-pill ${pulseClass}" data-entity="${this._escapeHtml(this._config.battery_entity)}" title="Bateria">
        <svg class="bat-svg" viewBox="0 0 24 12" aria-hidden="true">
          <rect x="1" y="1" width="18" height="10" rx="2.5" fill="none" stroke="${color}" stroke-width="1.5" />
          <rect x="20" y="3.5" width="2.5" height="5" rx="1" fill="${color}" />
          ${pct !== null ? `<rect x="3" y="3" width="${fillW}" height="6" rx="1" fill="${color}" />` : ""}
        </svg>
        <span>${text}</span>
      </button>
    `;
  }

  _renderMetricTile({ entityId, label, value, unit, iconSvg, accent }) {
    if (!entityId) return "";
    return `
      <button class="metric" data-entity="${this._escapeHtml(entityId)}" type="button">
        <div class="metric-icon" style="color: ${accent}; background: ${accent}1f;">
          ${iconSvg}
        </div>
        <div class="metric-body">
          <div class="metric-val">${this._escapeHtml(value)}<span class="metric-unit">${this._escapeHtml(unit)}</span></div>
          <div class="metric-lbl">${this._escapeHtml(label)}</div>
        </div>
      </button>
    `;
  }

  _render() {
    if (!this._config || !this._hass) return;

    const soil = this._getEntityState(this._config.moisture_entity);
    const temp = this._getEntityState(this._config.temperature_entity);
    const hum = this._getEntityState(this._config.humidity_entity);
    const bat = this._getEntityState(this._config.battery_entity);
    const lux = this._getEntityState(this._config.illuminance_entity);

    const status = this._computeStatus(soil, bat);
    const soilPct = soil.available && Number.isFinite(soil.num) ? Math.max(0, Math.min(100, soil.num)) : NaN;
    const soilMin = Math.max(0, Math.min(100, Number(this._config.soil_min ?? 35)));

    const iconTemp = `<svg viewBox="0 0 24 24"><path fill="currentColor" d="M15 13V5a3 3 0 0 0-6 0v8a5 5 0 1 0 6 0m-3-9a1 1 0 0 1 1 1v3h-2V5a1 1 0 0 1 1-1Z"/></svg>`;
    const iconHum = `<svg viewBox="0 0 24 24"><path fill="currentColor" d="M12 2.69l5.66 5.66a8 8 0 1 1-11.31 0L12 2.69m0 2.83L8.46 9.05a5 5 0 1 0 7.08 0L12 5.52Z"/></svg>`;
    const iconLux = `<svg viewBox="0 0 24 24"><path fill="currentColor" d="M12 7a5 5 0 1 0 0 10 5 5 0 0 0 0-10m0-5l1.5 3h-3L12 2m0 20l-1.5-3h3L12 22M2 12l3-1.5v3L2 12m20 0l-3 1.5v-3L22 12M4.93 4.93l3.18 1.06-2.12 2.12-1.06-3.18m14.14 14.14l-3.18-1.06 2.12-2.12 1.06 3.18m0-14.14l-1.06 3.18-2.12-2.12 3.18-1.06M4.93 19.07l1.06-3.18 2.12 2.12-3.18 1.06Z"/></svg>`;

    const tiles = [
      this._renderMetricTile({
        entityId: this._config.temperature_entity,
        label: "Temperatura",
        value: temp.available ? this._formatNumber(temp.num, 1) : "--",
        unit: temp.available ? (temp.unit || "°C") : "",
        iconSvg: iconTemp,
        accent: "#ff8a65",
      }),
      this._renderMetricTile({
        entityId: this._config.humidity_entity,
        label: "Powietrze",
        value: hum.available ? this._formatNumber(hum.num, 0) : "--",
        unit: hum.available ? (hum.unit || "%") : "",
        iconSvg: iconHum,
        accent: "#4fc3f7",
      }),
      this._renderMetricTile({
        entityId: this._config.illuminance_entity,
        label: "Światło",
        value: lux.available ? this._formatNumber(lux.num, 0) : "--",
        unit: lux.available ? ` ${lux.unit || "lx"}` : "",
        iconSvg: iconLux,
        accent: "#ffd54f",
      }),
    ].filter(Boolean);

    this.shadowRoot.innerHTML = `
      <style>
        :host {
          display: block;
          height: 100%;
        }

        ha-card {
          height: 100%;
          box-sizing: border-box;
          padding: 14px 16px;
          display: flex;
          flex-direction: column;
          justify-content: space-between;
          gap: 12px;
          background: var(--ha-card-background, var(--card-background-color, rgba(28, 28, 30, 0.85)));
          border-radius: var(--ha-card-border-radius, 12px);
          color: var(--primary-text-color, #e6e6e6);
          overflow: hidden;
        }

        .top {
          display: flex;
          align-items: center;
          gap: 14px;
        }

        .plant-btn {
          background: none;
          border: none;
          padding: 0;
          margin: 0;
          cursor: pointer;
          flex-shrink: 0;
          width: 74px;
          height: 78px;
          display: flex;
          align-items: center;
          justify-content: center;
          border-radius: 12px;
          transition: transform 0.2s ease;
        }

        .plant-btn:hover {
          transform: scale(1.04);
        }

        .plant-svg {
          width: 74px;
          height: 78px;
          display: block;
        }

        .info {
          flex: 1;
          min-width: 0;
          display: flex;
          flex-direction: column;
          gap: 8px;
        }

        .header-row {
          display: flex;
          align-items: flex-start;
          justify-content: space-between;
          gap: 8px;
        }

        .title-block {
          min-width: 0;
        }

        .name {
          font-size: 16px;
          font-weight: 600;
          line-height: 1.2;
          white-space: nowrap;
          overflow: hidden;
          text-overflow: ellipsis;
        }

        .subtitle-row {
          display: flex;
          align-items: center;
          gap: 6px;
          margin-top: 4px;
          flex-wrap: wrap;
        }

        .status-chip {
          display: inline-flex;
          align-items: center;
          gap: 5px;
          font-size: 11px;
          font-weight: 600;
          padding: 2px 8px;
          border-radius: 999px;
          color: ${status.accent};
          background: ${status.accent}22;
          letter-spacing: 0.01em;
        }

        .status-dot {
          width: 6px;
          height: 6px;
          border-radius: 50%;
          background: ${status.accent};
        }

        .species {
          font-size: 12px;
          color: var(--secondary-text-color, #9e9e9e);
          white-space: nowrap;
          overflow: hidden;
          text-overflow: ellipsis;
        }

        .bat-pill {
          display: inline-flex;
          align-items: center;
          gap: 5px;
          background: rgba(255, 255, 255, 0.06);
          border: 1px solid rgba(255, 255, 255, 0.08);
          border-radius: 999px;
          padding: 4px 9px;
          color: var(--primary-text-color, #e6e6e6);
          font-size: 12px;
          font-weight: 600;
          cursor: pointer;
          flex-shrink: 0;
          transition: background 0.15s ease;
        }

        .bat-pill:hover {
          background: rgba(255, 255, 255, 0.12);
        }

        .bat-pill.bat-low {
          border-color: rgba(239, 83, 80, 0.55);
          background: rgba(239, 83, 80, 0.14);
        }

        .bat-svg {
          width: 20px;
          height: 11px;
          display: block;
        }

        .soil-block {
          background: none;
          border: none;
          padding: 0;
          margin: 0;
          text-align: left;
          cursor: pointer;
          color: inherit;
          width: 100%;
        }

        .soil-header {
          display: flex;
          justify-content: space-between;
          align-items: baseline;
          margin-bottom: 5px;
        }

        .soil-label {
          font-size: 12px;
          color: var(--secondary-text-color, #9e9e9e);
        }

        .soil-value {
          font-size: 15px;
          font-weight: 700;
          color: ${status.offline ? "var(--secondary-text-color, #9e9e9e)" : status.accent};
        }

        .soil-track {
          position: relative;
          height: 8px;
          border-radius: 999px;
          background: rgba(255, 255, 255, 0.09);
          overflow: visible;
        }

        .soil-fill {
          height: 100%;
          border-radius: 999px;
          background: linear-gradient(90deg, ${status.accent}aa, ${status.accent});
          width: ${Number.isFinite(soilPct) ? soilPct : 0}%;
          transition: width 0.4s ease;
        }

        .soil-marker {
          position: absolute;
          top: -2px;
          bottom: -2px;
          left: ${soilMin}%;
          width: 2px;
          border-radius: 2px;
          background: rgba(255, 255, 255, 0.55);
          pointer-events: none;
        }

        .metrics {
          display: grid;
          grid-template-columns: repeat(${Math.max(1, tiles.length)}, minmax(0, 1fr));
          gap: 8px;
        }

        .metric {
          display: flex;
          align-items: center;
          gap: 10px;
          padding: 8px 10px;
          border-radius: 10px;
          background: rgba(255, 255, 255, 0.045);
          border: 1px solid rgba(255, 255, 255, 0.06);
          color: inherit;
          cursor: pointer;
          text-align: left;
          min-width: 0;
          transition: background 0.15s ease, border-color 0.15s ease;
        }

        .metric:hover {
          background: rgba(255, 255, 255, 0.09);
          border-color: rgba(255, 255, 255, 0.14);
        }

        .metric-icon {
          width: 30px;
          height: 30px;
          border-radius: 8px;
          display: flex;
          align-items: center;
          justify-content: center;
          flex-shrink: 0;
        }

        .metric-icon svg {
          width: 18px;
          height: 18px;
        }

        .metric-body {
          min-width: 0;
        }

        .metric-val {
          font-size: 14px;
          font-weight: 700;
          line-height: 1.2;
          white-space: nowrap;
        }

        .metric-unit {
          font-size: 11px;
          font-weight: 500;
          opacity: 0.78;
          margin-left: 1px;
        }

        .metric-lbl {
          font-size: 11px;
          color: var(--secondary-text-color, #9e9e9e);
          white-space: nowrap;
          overflow: hidden;
          text-overflow: ellipsis;
        }
      </style>

      <ha-card>
        <div class="top">
          <button class="plant-btn" data-entity="${this._escapeHtml(this._config.moisture_entity)}" title="Pokaż historię wilgotności gleby">
            ${this._renderPlantSvg(status, soilPct)}
          </button>

          <div class="info">
            <div class="header-row">
              <div class="title-block">
                <div class="name">${this._escapeHtml(this._config.name)}</div>
                <div class="subtitle-row">
                  <span class="status-chip">
                    <span class="status-dot"></span>
                    ${this._escapeHtml(status.label)}
                  </span>
                  ${this._config.species ? `<span class="species">${this._escapeHtml(this._config.species)}</span>` : ""}
                </div>
              </div>
              ${this._renderBatteryBadge(bat)}
            </div>

            <button class="soil-block" data-entity="${this._escapeHtml(this._config.moisture_entity)}" type="button" title="Wilgotność gleby (znacznik = próg ${soilMin}%)">
              <div class="soil-header">
                <span class="soil-label">Wilgotność gleby</span>
                <span class="soil-value">${soil.available ? `${this._formatNumber(soilPct, 0)}%` : "niedostępny"}</span>
              </div>
              <div class="soil-track">
                <div class="soil-fill"></div>
                <div class="soil-marker"></div>
              </div>
            </button>
          </div>
        </div>

        ${tiles.length > 0 ? `<div class="metrics">${tiles.join("")}</div>` : ""}
      </ha-card>
    `;

    this.shadowRoot.querySelectorAll("[data-entity]").forEach((el) => {
      el.addEventListener("click", () => this._openMoreInfo(el.dataset.entity));
    });
  }
}

if (!customElements.get("planter-card")) {
  customElements.define("planter-card", PlanterCard);
}

window.customCards = window.customCards || [];
if (!window.customCards.some((c) => c.type === "planter-card")) {
  window.customCards.push({
    type: "planter-card",
    name: "Planter (PlantCare)",
    description: "Karta inteligentnej doniczki BTHome: grafika kwiatka, wilgotność gleby, temperatura, powietrze i bateria.",
    preview: true,
  });
}
