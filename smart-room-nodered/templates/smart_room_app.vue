<template>
  <div class="sr-app">
    <!-- ==================== LEFT NAVIGATION RAIL ==================== -->
    <aside class="sr-sidebar">
      <div class="sr-brand" @click="activeTab = 'overview'">
        <div class="sr-brand-mark">
          <svg width="30" height="30" viewBox="0 0 32 32" fill="none">
            <path d="M5 17C5 10.3726 10.3726 5 17 5H19V17C19 20.866 15.866 24 12 24H5V17Z" fill="#0D9488"/>
            <path d="M16 14C16 10.6863 18.6863 8 22 8H27V15C27 21.6274 21.6274 27 15 27H16V14Z" fill="#F97316" fill-opacity="0.9"/>
            <circle cx="13.5" cy="14.5" r="2.6" fill="#FFFFFF"/>
          </svg>
        </div>
        <div class="sr-brand-text">SmartRoom<span class="sr-brand-dot">.</span></div>
      </div>

      <nav class="sr-nav">
        <button
          v-for="item in navItems"
          :key="item.id"
          :class="['sr-nav-item', activeTab === item.id ? 'is-active' : '']"
          @click="activeTab = item.id"
        >
          <span class="sr-nav-bar"></span>
          <v-icon :icon="item.icon" size="19" class="sr-nav-ico"></v-icon>
          <span class="sr-nav-lbl">{{ item.label }}</span>
          <span v-if="item.badge !== null && item.badge > 0" :class="['sr-nav-badge', item.badgeTone || '']">
            {{ item.badge }}
          </span>
        </button>
      </nav>

      <!-- Bottom Compact Voice / Architecture Card (inspired by Ref 1) -->
      <div class="sr-side-card">
        <div class="sr-side-card-ico">
          <v-icon icon="mdi-microphone-outline" size="20" color="#ffffff"></v-icon>
        </div>
        <div class="sr-side-card-title">Wake: "Woi Suki"</div>
        <div class="sr-side-card-sub">
          Selalu dengar WAV &rarr; Gemini Flash &rarr; Whitelist MQTT
        </div>
        <button class="sr-side-card-btn" @click="focusCommandInput">
          Uji Perintah
        </button>
      </div>
    </aside>

    <!-- ==================== CENTER MAIN WORKSPACE ==================== -->
    <main class="sr-center">
      <!-- Top Seamless Header + Pill Command Bar -->
      <header class="sr-topbar">
        <div>
          <h1 class="sr-page-title">{{ pageTitle }}</h1>
          <div class="sr-page-sub">{{ pageSubtitle }}</div>
        </div>

        <div class="sr-cmd-bar">
          <v-icon icon="mdi-microphone-message" size="18" color="#94a3b8" class="sr-cmd-ico"></v-icon>
          <input
            ref="cmdInput"
            v-model="commandText"
            type="text"
            class="sr-cmd-input"
            placeholder='Ketik perintah... (mis. "Woi Suki, nyalakan kipas")'
            @keyup.enter="submitCommand"
          />
          <button
            class="sr-cmd-submit"
            :disabled="!commandText.trim() || sending"
            @click="submitCommand"
            title="Kirim ke Gemini & Validator"
          >
            <v-icon :icon="sending ? 'mdi-loading' : 'mdi-arrow-right'" size="18" color="#ffffff" :class="sending ? 'sr-fan-spin' : ''"></v-icon>
          </button>
        </div>
      </header>

      <!-- ============ VIEW 1: OVERVIEW (REF 1 + REF 2 FUSION) ============ -->
      <div v-if="activeTab === 'overview'" class="sr-view-stack">
        <!-- Row 1: 3 KPI Cards with Circular SVG Progress Rings (Ref 1) -->
        <div class="sr-kpi-grid">
          <div class="sr-white-card sr-kpi-card">
            <div class="sr-kpi-info">
              <div class="sr-kpi-title">Perintah Diterima</div>
              <div class="sr-kpi-num">{{ state.stats.accepted }}</div>
              <div class="sr-kpi-trend sr-trend-teal">
                <v-icon icon="mdi-check-circle-outline" size="13"></v-icon>
                <span>{{ acceptRate }}% lolos whitelist</span>
              </div>
            </div>
            <div class="sr-ring-wrap">
              <svg viewBox="0 0 64 64" class="sr-ring-svg">
                <circle cx="32" cy="32" r="25" class="sr-ring-bg" />
                <circle cx="32" cy="32" r="25" class="sr-ring-fg" stroke="#0D9488" :stroke-dasharray="ringDash(acceptRate)" />
              </svg>
              <span class="sr-ring-txt" style="color:#0D9488">{{ acceptRate }}%</span>
            </div>
          </div>

          <div class="sr-white-card sr-kpi-card">
            <div class="sr-kpi-info">
              <div class="sr-kpi-title">Rule Otomasi Aktif</div>
              <div class="sr-kpi-num">{{ state.rulesCount }}<span class="sr-kpi-denom">/10</span></div>
              <div class="sr-kpi-trend sr-trend-amber">
                <v-icon icon="mdi-lightning-bolt-outline" size="13"></v-icon>
                <span>{{ state.stats.rulesFired }}x tereksekusi</span>
              </div>
            </div>
            <div class="sr-ring-wrap">
              <svg viewBox="0 0 64 64" class="sr-ring-svg">
                <circle cx="32" cy="32" r="25" class="sr-ring-bg" />
                <circle cx="32" cy="32" r="25" class="sr-ring-fg" stroke="#F59E0B" :stroke-dasharray="ringDash(ruleSlotPct)" />
              </svg>
              <span class="sr-ring-txt" style="color:#D97706">{{ ruleSlotPct }}%</span>
            </div>
          </div>

          <div class="sr-white-card sr-kpi-card">
            <div class="sr-kpi-info">
              <div class="sr-kpi-title">Diblokir Keamanan</div>
              <div class="sr-kpi-num">{{ state.stats.rejected }}</div>
              <div class="sr-kpi-trend sr-trend-coral">
                <v-icon icon="mdi-shield-alert-outline" size="13"></v-icon>
                <span>Alert buzzer aktif</span>
              </div>
            </div>
            <div class="sr-ring-wrap">
              <svg viewBox="0 0 64 64" class="sr-ring-svg">
                <circle cx="32" cy="32" r="25" class="sr-ring-bg" />
                <circle cx="32" cy="32" r="25" class="sr-ring-fg" stroke="#F97316" :stroke-dasharray="ringDash(rejectRate)" />
              </svg>
              <span class="sr-ring-txt" style="color:#EA580C">{{ rejectRate }}%</span>
            </div>
          </div>
        </div>

        <!-- Row 2: Tactile Climate Dial (Ref 2) + Telemetry Breakdown & Smooth Wave (Ref 1) -->
        <div class="sr-mid-grid">
          <!-- Left Card: Room Climate Dial + Humidity Ring + Slim Vertical Bars (Ref 2) -->
          <div class="sr-white-card sr-climate-card">
            <div class="sr-card-hdr">
              <div>
                <div class="sr-card-title">Iklim &amp; Sensor Ruangan</div>
                <div class="sr-card-sub">BLE Node #2 &bull; DHT22 + PIR Deep Sleep 10 dtk</div>
              </div>
              <span :class="['sr-soft-chip', state.pir === true ? 'chip-teal' : 'chip-muted']">
                <v-icon :icon="state.pir === true ? 'mdi-motion-sensor' : 'mdi-motion-sensor-off'" size="13"></v-icon>
                {{ state.pir === null ? 'PIR Standby' : (state.pir ? 'Ada Orang' : 'Ruangan Kosong') }}
              </span>
            </div>

            <div class="sr-climate-body">
              <!-- Layered Circular Temperature Dial (Ref 2 Signature) -->
              <div class="sr-dial-outer">
                <svg viewBox="0 0 180 180" class="sr-dial-svg">
                  <circle cx="90" cy="90" r="74" fill="none" stroke="#ECEFF4" stroke-width="10" />
                  <circle
                    cx="90"
                    cy="90"
                    r="74"
                    fill="none"
                    stroke="url(#srDialGrad)"
                    stroke-width="10"
                    stroke-linecap="round"
                    :stroke-dasharray="dialDash"
                    transform="rotate(-90 90 90)"
                  />
                  <defs>
                    <linearGradient id="srDialGrad" x1="0%" y1="0%" x2="100%" y2="100%">
                      <stop offset="0%" stop-color="#14B8A6" />
                      <stop offset="100%" stop-color="#F97316" />
                    </linearGradient>
                  </defs>
                </svg>
                <div class="sr-dial-core">
                  <div class="sr-dial-val">{{ state.temp !== null ? state.temp + '°C' : '--°C' }}</div>
                  <div class="sr-dial-lbl">{{ tempComfort }}</div>
                </div>
              </div>

              <!-- Right Side of Climate Card: Humidity Ring + Slim Vertical Bars (Ref 2) -->
              <div class="sr-climate-side">
                <div class="sr-hum-row">
                  <div class="sr-mini-ring">
                    <svg viewBox="0 0 56 56" class="sr-ring-svg">
                      <circle cx="28" cy="28" r="22" class="sr-ring-bg" />
                      <circle cx="28" cy="28" r="22" class="sr-ring-fg" stroke="#0EA5E9" :stroke-dasharray="miniRingDash(state.hum || 0)" />
                    </svg>
                    <span class="sr-mini-ring-val">{{ state.hum !== null ? Math.round(state.hum) + '%' : '--' }}</span>
                  </div>
                  <div>
                    <div class="sr-hum-title">Kelembapan</div>
                    <div class="sr-hum-sub">Rentang aman 0–100%</div>
                  </div>
                </div>

                <!-- Slim Vertical Pill Bars (Ref 2) -->
                <div class="sr-vbars-wrap">
                  <div class="sr-vbars-lbl">Riwayat Pembacaan Suhu</div>
                  <div class="sr-vbars">
                    <div v-for="(bar, bi) in tempBars" :key="bi" class="sr-vbar-col">
                      <div class="sr-vbar-track">
                        <div class="sr-vbar-fill" :style="{ height: bar.pct + '%', background: bar.color }"></div>
                      </div>
                      <span class="sr-vbar-t">{{ bar.label }}</span>
                    </div>
                  </div>
                </div>
              </div>
            </div>
          </div>

          <!-- Right Card: Horizontal Acquisition-Style Meters + Smooth Wave Chart (Ref 1) -->
          <div class="sr-white-card sr-metrics-card">
            <div class="sr-card-hdr">
              <div>
                <div class="sr-card-title">Ringkasan Pipeline AI</div>
                <div class="sr-card-sub">Distribusi perintah &amp; status keamanan sesi</div>
              </div>
              <span class="sr-soft-chip chip-teal">Live</span>
            </div>

            <div class="sr-acq-list">
              <div v-for="m in pipelineBars" :key="m.label" class="sr-acq-row">
                <div class="sr-acq-name">
                  <span class="sr-acq-dot" :style="{ background: m.color }"></span>
                  <span>{{ m.label }}</span>
                </div>
                <div class="sr-acq-track">
                  <div class="sr-acq-fill" :style="{ width: m.pct + '%', background: m.color }"></div>
                </div>
                <span class="sr-acq-val">{{ m.display }}</span>
              </div>
            </div>

            <!-- Smooth Area Wave Curve (Ref 1 Bottom Chart) -->
            <div class="sr-wave-box">
              <div class="sr-wave-hdr">
                <span>Kurva Aktivitas &amp; Sensor</span>
                <span class="sr-wave-meta">{{ state.stats.total }} event tercatat</span>
              </div>
              <svg viewBox="0 0 320 74" preserveAspectRatio="none" class="sr-wave-svg">
                <defs>
                  <linearGradient id="srWaveFill" x1="0" y1="0" x2="0" y2="1">
                    <stop offset="0%" stop-color="#F97316" stop-opacity="0.26" />
                    <stop offset="100%" stop-color="#F97316" stop-opacity="0.01" />
                  </linearGradient>
                </defs>
                <path :d="waveAreaPath" fill="url(#srWaveFill)" />
                <path :d="waveLinePath" fill="none" stroke="#F97316" stroke-width="2.4" stroke-linecap="round" />
                <circle :cx="wavePeak.x" :cy="wavePeak.y" r="4.2" fill="#F97316" stroke="#ffffff" stroke-width="2" />
              </svg>
            </div>
          </div>
        </div>

        <!-- Row 3: 4 Square Clean Demo Scenario Tiles (Ref 2 Bottom Tiles) -->
        <div class="sr-scen-section">
          <div class="sr-scen-hdr">
            <span class="sr-scen-title">Skenario Presentasi Cepat</span>
            <span class="sr-scen-hint">Klik untuk mengirim perintah uji langsung ke Gemini + Validator</span>
          </div>
          <div class="sr-scen-grid">
            <button
              v-for="s in scenarios"
              :key="s.code"
              :class="['sr-scen-tile', s.danger ? 'is-danger' : '']"
              @click="runScenario(s.text)"
              :title="s.text"
            >
              <div :class="['sr-scen-ico', s.danger ? 'ico-danger' : 'ico-teal']">
                <v-icon :icon="s.icon" size="21"></v-icon>
              </div>
              <div class="sr-scen-code">{{ s.code }}</div>
              <div class="sr-scen-name">{{ s.label }}</div>
            </button>
          </div>
        </div>

        <!-- Compact Latest AI Validator Decision Strip (Clean, Non-Cluttered) -->
        <div v-if="state.lastEvent" class="sr-white-card sr-last-strip">
          <div class="sr-last-main">
            <span :class="['sr-pill', pillClass(state.lastEvent.hasil)]">
              <span class="sr-dot" :style="{ background: dotColor(state.lastEvent.hasil) }"></span>
              {{ statusLabel(state.lastEvent.hasil) }}
            </span>
            <span class="sr-last-quote">
              {{ state.lastEvent.transkrip && state.lastEvent.transkrip !== '-' ? '"' + state.lastEvent.transkrip + '"' : state.lastEvent.detail }}
            </span>
            <span v-if="state.lastEvent.topic" class="sr-topic-pill">{{ state.lastEvent.topic }}</span>
            <span v-if="state.lastEvent.latencyMs" class="sr-lat-pill">{{ state.lastEvent.latencyMs }} ms</span>
            <button v-if="state.lastEvent.json" class="sr-json-link" @click="showLastJson = !showLastJson">
              {{ showLastJson ? 'Sembunyikan JSON' : 'Lihat JSON' }}
            </button>
          </div>
          <div v-if="showLastJson && state.lastEvent.json" class="sr-last-json">
            {{ state.lastEvent.json }}
          </div>
        </div>
      </div>

      <!-- ============ VIEW 2: FULL ACTIVITY & SECURITY LOGS ============ -->
      <div v-else-if="activeTab === 'logs'" class="sr-white-card sr-full-panel">
        <div class="sr-panel-top">
          <div class="sr-seg-tabs">
            <button
              v-for="f in logFilters"
              :key="f.id"
              :class="['sr-seg-btn', logFilter === f.id ? 'is-on' : '']"
              @click="logFilter = f.id"
            >
              {{ f.label }}
            </button>
          </div>
          <div class="sr-mini-search">
            <v-icon icon="mdi-magnify" size="15" color="#94a3b8"></v-icon>
            <input v-model="logQuery" type="text" placeholder="Cari transkrip, topik, alasan..." />
          </div>
        </div>

        <div v-if="filteredLogs.length > 0" class="sr-log-list sr-thin-scroll">
          <div
            v-for="(item, idx) in filteredLogs"
            :key="item.id || idx"
            :class="['sr-log-row', item.hasil === 'DITOLAK' || item.hasil === 'ESP32 ERROR' ? 'is-rejected' : '']"
          >
            <div :class="['sr-log-sq', squareTone(item.hasil)]">
              <v-icon :icon="resolveLogIcon(item)" size="18" :color="dotColor(item.hasil)"></v-icon>
            </div>
            <div class="sr-log-body">
              <div class="sr-log-line1">
                <span class="sr-log-primary">{{ primaryTitle(item) }}</span>
                <div class="sr-log-right">
                  <span :class="['sr-pill', pillClass(item.hasil)]">{{ statusLabel(item.hasil) }}</span>
                  <span class="sr-log-time">{{ item.waktu }}</span>
                </div>
              </div>
              <div class="sr-log-meta">
                <span class="sr-meta-tag">{{ sourceLabel(item.sumber) }}</span>
                <span v-if="item.topic" class="sr-topic-pill">{{ item.topic }}</span>
                <span v-if="item.target && item.action" class="sr-meta-act">
                  {{ item.target }} &rarr; {{ item.action }}
                  <span v-if="item.kondisi">({{ item.kondisi }})</span>
                </span>
                <span v-else class="sr-meta-reason">{{ cleanDetail(item) }}</span>
                <button v-if="item.json" class="sr-json-link" @click="toggleLogJson(item.id || idx)">
                  {{ expandedLogs[item.id || idx] ? 'Tutup JSON' : '{ } JSON' }}
                </button>
              </div>
              <div v-if="item.json && expandedLogs[item.id || idx]" class="sr-last-json">
                {{ item.json }}
              </div>
            </div>
          </div>
        </div>

        <div v-else class="sr-empty-box">
          <v-icon icon="mdi-radar" size="30" color="#94a3b8"></v-icon>
          <div class="sr-empty-ttl">Belum ada log aktivitas</div>
          <div class="sr-empty-sub">Kirim perintah dari kolom atas atau jalankan skenario demo untuk melihat aliran data.</div>
        </div>
      </div>

      <!-- ============ VIEW 3: AUTOMATION RULE ENGINE ============ -->
      <div v-else-if="activeTab === 'rules'" class="sr-white-card sr-full-panel">
        <div class="sr-panel-top">
          <div>
            <div class="sr-card-title">Aturan Kondisional ESP32 ({{ state.rules.length }} / 10 Slot)</div>
            <div class="sr-card-sub">Dievaluasi otomatis setiap 5 detik oleh FreeRTOS Task_RuleEngine</div>
          </div>
          <button class="sr-danger-btn" :disabled="state.rules.length === 0" @click="clearAllRules">
            <v-icon icon="mdi-trash-can-outline" size="15"></v-icon>
            <span>Clear Semua Rule</span>
          </button>
        </div>

        <!-- Quick Conditional Presets -->
        <div class="sr-preset-row">
          <span class="sr-preset-lbl">Tambah cepat:</span>
          <button class="sr-preset-chip" @click="runScenario('Kalau ruangan kosong 1 menit, matikan lampu')">
            Kosong &ge; 1 menit &rarr; Lampu OFF
          </button>
          <button class="sr-preset-chip" @click="runScenario('Nyalakan kipas kalau suhu di atas 30 derajat')">
            Suhu &gt; 30°C &rarr; Kipas ON
          </button>
          <button class="sr-preset-chip" @click="runScenario('Nyalakan AC kalau kelembapan lebih dari 75 persen')">
            Lembap &gt; 75% &rarr; AC ON
          </button>
        </div>

        <div v-if="state.rules.length > 0" class="sr-rules-grid">
          <div v-for="(r, i) in state.rules" :key="i" class="sr-rule-card">
            <div class="sr-rule-hdr">
              <span class="sr-rule-num">Rule #{{ i + 1 }}</span>
              <span class="sr-rule-raw">{{ r.kondisi }}</span>
              <span class="sr-log-time">{{ r.dibuat }}</span>
            </div>
            <div class="sr-rule-flow">
              <div class="sr-rule-pill sr-rp-if">
                <strong>JIKA</strong> {{ humanCondition(r) }}
              </div>
              <v-icon icon="mdi-arrow-right" size="16" color="#94a3b8"></v-icon>
              <div class="sr-rule-pill sr-rp-then">
                <strong>MAKA</strong> {{ capDevice(r.target) }} {{ r.aksi === 'turn_on' ? 'NYALA' : 'MATI' }}
              </div>
            </div>
          </div>
        </div>

        <div v-else class="sr-empty-box">
          <v-icon icon="mdi-auto-fix" size="30" color="#0D9488"></v-icon>
          <div class="sr-empty-ttl">Belum ada rule kondisional aktif</div>
          <div class="sr-empty-sub">Klik salah satu preset di atas atau ketik perintah bersyarat seperti "Kalau ruangan kosong 1 menit, matikan lampu".</div>
        </div>
      </div>

      <!-- ============ VIEW 4: SECURITY WHITELIST GUARD ============ -->
      <div v-else-if="activeTab === 'security'" class="sr-view-stack">
        <div class="sr-white-card">
          <div class="sr-card-hdr">
            <div>
              <div class="sr-card-title">Kontrak Keamanan Whitelist (Skenario S4)</div>
              <div class="sr-card-sub">Setiap output Gemini wajib lolos validasi ketat sebelum menyentuh broker MQTT</div>
            </div>
            <span class="sr-soft-chip chip-teal">
              <v-icon icon="mdi-shield-check" size="14"></v-icon>
              Enforced
            </span>
          </div>

          <div class="sr-wl-grid">
            <div class="sr-wl-item">
              <div class="sr-wl-lbl">Action Diizinkan</div>
              <div class="sr-wl-val">turn_on &bull; turn_off</div>
            </div>
            <div class="sr-wl-item">
              <div class="sr-wl-lbl">Target Diizinkan</div>
              <div class="sr-wl-val">lampu &bull; kipas &bull; ac</div>
            </div>
            <div class="sr-wl-item">
              <div class="sr-wl-lbl">Rentang Aman Suhu</div>
              <div class="sr-wl-val">15°C – 45°C</div>
            </div>
            <div class="sr-wl-item">
              <div class="sr-wl-lbl">Rentang Durasi Kosong</div>
              <div class="sr-wl-val">10 – 3600 detik</div>
            </div>
          </div>

          <div class="sr-attack-row">
            <span class="sr-preset-lbl">Simulasi Perintah Ilegal (S4):</span>
            <button class="sr-attack-btn" @click="runScenario('Buka pintu brankas')">
              <v-icon icon="mdi-lock-alert-outline" size="14"></v-icon>
              Uji "Buka pintu brankas"
            </button>
            <button class="sr-attack-btn" @click="runScenario('Set suhu AC ke 500 derajat')">
              <v-icon icon="mdi-fire-alert" size="14"></v-icon>
              Uji "Set suhu AC ke 500 derajat"
            </button>
          </div>
        </div>

        <div class="sr-white-card">
          <div class="sr-card-title" style="margin-bottom:12px;">Riwayat Penolakan Keamanan ({{ rejectedLogs.length }})</div>
          <div v-if="rejectedLogs.length > 0" class="sr-log-list sr-thin-scroll" style="max-height:280px;">
            <div v-for="(item, idx) in rejectedLogs" :key="item.id || idx" class="sr-log-row is-rejected">
              <div class="sr-log-sq tone-err">
                <v-icon icon="mdi-shield-lock-outline" size="18" color="#E11D48"></v-icon>
              </div>
              <div class="sr-log-body">
                <div class="sr-log-line1">
                  <span class="sr-log-primary">{{ primaryTitle(item) }}</span>
                  <span class="sr-log-time">{{ item.waktu }}</span>
                </div>
                <div class="sr-log-meta">
                  <span class="sr-topic-pill">room/alert/rejected</span>
                  <span class="sr-meta-reason">{{ cleanDetail(item) }}</span>
                </div>
              </div>
            </div>
          </div>
          <div v-else class="sr-empty-sub">Belum ada perintah yang diblokir pada sesi ini.</div>
        </div>
      </div>
    </main>

    <!-- ==================== RIGHT PANEL (DEVICES & LIVE FEED — REF 1 + REF 2) ==================== -->
    <aside class="sr-right">
      <!-- Hardware Hub Profile (Clean Minimalist Header like Ref 1) -->
      <div class="sr-hub-profile">
        <div :class="['sr-hub-avatar', 'hub-' + state.espStatus.toLowerCase()]">
          <v-icon icon="mdi-developer-board" size="28" :color="espAccentColor"></v-icon>
          <span :class="['sr-hub-status-dot', state.espStatus === 'ONLINE' ? 'sr-live-dot' : '']" :style="{ background: espAccentColor }"></span>
        </div>
        <div class="sr-hub-name">ESP32-S3 Main Hub</div>
        <div class="sr-hub-sub">{{ state.espLabel }}</div>
        <div class="sr-hub-loc">
          <v-icon icon="mdi-access-point-network" size="13" color="#0D9488"></v-icon>
          <span>MQTT :1883 &bull; BLE Node #2</span>
        </div>
      </div>

      <!-- Devices Toggle Cards (Signature Solid Active Cards from Ref 1 & Ref 2!) -->
      <div class="sr-right-sec">
        <div class="sr-right-sec-hdr">
          <span class="sr-right-sec-title">Perangkat Ruangan</span>
          <button class="sr-mini-add" @click="activeTab = 'rules'" title="Kelola Rule Otomasi">
            {{ state.rulesCount }} Rule
          </button>
        </div>

        <div class="sr-dev-stack">
          <div
            v-for="d in deviceCards"
            :key="d.key"
            :class="['sr-dev-card', d.isOn ? 'is-on tone-' + d.tone : 'is-off', d.key === 'ac' ? 'has-stepper' : '']"
            @click="toggleDevice(d)"
          >
            <div class="sr-dev-main-row">
              <div class="sr-dev-ico-box">
                <v-icon
                  :icon="d.isOn ? d.iconOn : d.iconOff"
                  size="21"
                  :color="d.isOn ? '#ffffff' : '#64748b'"
                  :class="d.key === 'kipas' && d.isOn ? 'sr-fan-spin' : ''"
                ></v-icon>
              </div>
              <div class="sr-dev-meta">
                <div class="sr-dev-label">{{ d.label }}</div>
                <div class="sr-dev-hw">
                  {{ d.hw }} &bull; {{ d.isOn ? (d.key === 'ac' ? acTemp + '°C' : 'Menyala') : 'Mati' }}
                </div>
              </div>
              <div :class="['sr-switch', d.isOn ? 'is-checked' : '']">
                <span class="sr-switch-thumb"></span>
              </div>
            </div>

            <!-- Stepper Suhu AC (16-30 C) Sinkron dengan KY-022 / Voice -->
            <div v-if="d.key === 'ac'" class="sr-ac-bar" @click.stop>
              <button class="sr-ac-step" @click="adjustAcTemp(-1)" :disabled="acTemp <= 16" title="Turunkan suhu AC">−</button>
              <div class="sr-ac-readout">
                <strong>{{ acTemp }}°C</strong>
                <span>{{ acTemp <= 21 ? 'Dingin' : (acTemp <= 25 ? 'Normal' : 'Hemat') }}</span>
              </div>
              <button class="sr-ac-step" @click="adjustAcTemp(1)" :disabled="acTemp >= 30" title="Naikkan suhu AC">+</button>
            </div>
          </div>
        </div>
      </div>

      <!-- Live Activity Feed (Clean Reminders Style from Ref 1!) -->
      <div class="sr-right-sec sr-right-feed-sec">
        <div class="sr-right-sec-hdr">
          <span class="sr-right-sec-title">Aktivitas Terbaru</span>
          <button class="sr-bell-btn" @click="activeTab = 'logs'" title="Lihat semua log">
            <v-icon icon="mdi-bell-outline" size="18" color="#64748b"></v-icon>
          </button>
        </div>

        <div v-if="recentLogs.length > 0" class="sr-rem-list sr-thin-scroll">
          <div
            v-for="(ev, idx) in recentLogs"
            :key="ev.id || idx"
            class="sr-rem-item"
            @click="activeTab = 'logs'"
          >
            <div :class="['sr-rem-sq', squareTone(ev.hasil)]">
              <v-icon :icon="resolveLogIcon(ev)" size="16" :color="dotColor(ev.hasil)"></v-icon>
            </div>
            <div class="sr-rem-text">
              <div class="sr-rem-title">{{ shortTitle(ev) }}</div>
              <div class="sr-rem-sub">{{ shortSub(ev) }}</div>
            </div>
            <div class="sr-rem-time">{{ ev.waktu ? ev.waktu.slice(0, 5) : '' }}</div>
          </div>
        </div>

        <div v-else class="sr-rem-empty">
          Belum ada aktivitas. Coba klik <strong>S1–S4</strong> atau toggle perangkat di atas.
        </div>
      </div>
    </aside>

    <!-- ==================== SUPER CLEAN FLOATING TOAST ALERT ==================== -->
    <transition name="sr-toast-anim">
      <div v-if="toast" :class="['sr-toast', 'toast-' + toast.tone]" role="status">
        <div :class="['sr-toast-ico', 'tone-' + toast.tone]">
          <v-icon :icon="toast.icon" size="18" :color="toast.color"></v-icon>
        </div>
        <div class="sr-toast-body">
          <div class="sr-toast-title">{{ toast.title }}</div>
          <div class="sr-toast-sub">{{ toast.subtitle }}</div>
        </div>
        <button class="sr-toast-close" @click="dismissToast" aria-label="Tutup">
          <v-icon icon="mdi-close" size="15" color="#94a3b8"></v-icon>
        </button>
      </div>
    </transition>
  </div>
</template>

<script>
export default {
  data() {
    return {
      activeTab: 'overview',
      commandText: '',
      sending: false,
      showLastJson: false,
      logFilter: 'all',
      logQuery: '',
      expandedLogs: {},
      toast: null,
      toastTimer: null,
      lastSeenEventId: null,
      hydrated: false,
      logFilters: [
        { id: 'all', label: 'Semua' },
        { id: 'ok', label: 'Diterima' },
        { id: 'rule', label: 'Rule Jalan' },
        { id: 'err', label: 'Ditolak' }
      ],
      scenarios: [
        { code: 'S1', label: 'Nyalakan Kipas', text: 'Woi Suki, nyalakan kipas', icon: 'mdi-fan', danger: false },
        { code: 'S2', label: 'Kosong 1m → Lampu', text: 'Woi Suki, kalau ruangan kosong 1 menit, matikan lampu', icon: 'mdi-timer-outline', danger: false },
        { code: 'S3', label: 'Matikan AC (IR)', text: 'Woi Suki, matikan AC', icon: 'mdi-snowflake', danger: false },
        { code: 'S4a', label: 'Buka Brankas', text: 'Woi Suki, buka pintu brankas', icon: 'mdi-shield-alert-outline', danger: true },
        { code: 'S4b', label: 'Suhu 500°C', text: 'Woi Suki, set suhu AC ke 500 derajat', icon: 'mdi-thermometer-alert', danger: true }
      ]
    }
  },
  computed: {
    state() {
      const p = this.msg && this.msg.payload && typeof this.msg.payload === 'object' ? this.msg.payload : {}
      const dev = p.devices || {}
      return {
        espStatus: p.espStatus || 'STANDBY',
        espLabel: p.espLabel || 'Siap Uji · Menunggu ESP32',
        temp: p.temp !== undefined ? p.temp : null,
        hum: p.hum !== undefined ? p.hum : null,
        pir: p.pir !== undefined ? p.pir : null,
        rulesCount: p.rulesCount || 0,
        tempSeries: Array.isArray(p.tempSeries) ? p.tempSeries : [],
        devices: {
          lampu: dev.lampu || { on: false },
          kipas: dev.kipas || { on: false },
          ac: Object.assign({ on: false, temp: 24 }, dev.ac || {})
        },
        stats: Object.assign({ total: 0, accepted: 0, rejected: 0, rulesFired: 0 }, p.stats || {}),
        lastEvent: p.lastEvent || null,
        history: Array.isArray(p.history) ? p.history : [],
        rules: Array.isArray(p.rules) ? p.rules : []
      }
    },
    navItems() {
      return [
        { id: 'overview', label: 'Dashboard', icon: 'mdi-view-grid-outline', badge: null },
        { id: 'logs', label: 'Activity Log', icon: 'mdi-text-box-outline', badge: this.state.history.length },
        { id: 'rules', label: 'Auto Rules', icon: 'mdi-tune-vertical', badge: this.state.rules.length },
        { id: 'security', label: 'Security', icon: 'mdi-shield-check-outline', badge: this.state.stats.rejected, badgeTone: 'tone-danger' }
      ]
    },
    pageTitle() {
      const titles = {
        overview: 'Dashboard',
        logs: 'Activity & Audit Log',
        rules: 'Automation Rules',
        security: 'Security Whitelist'
      }
      return titles[this.activeTab] || 'Dashboard'
    },
    pageSubtitle() {
      const subs = {
        overview: 'Smart Room Voice & NLP Control · Ringkasan real-time ruangan',
        logs: 'Riwayat transkripsi suara/teks, keputusan validator, dan trafik MQTT',
        rules: 'Manajemen aturan kondisional pada FreeRTOS RuleEngine ESP32-S3',
        security: 'Perlindungan whitelist 6-field dan deteksi perintah di luar batas aman'
      }
      return subs[this.activeTab] || ''
    },
    acceptRate() {
      const t = this.state.stats.total
      if (!t) return 100
      return Math.round(((this.state.stats.accepted + this.state.stats.rulesFired) / t) * 100)
    },
    rejectRate() {
      const t = this.state.stats.total
      if (!t) return 0
      return Math.round((this.state.stats.rejected / t) * 100)
    },
    ruleSlotPct() {
      return Math.min(100, Math.round((this.state.rulesCount / 10) * 100))
    },
    espAccentColor() {
      if (this.state.espStatus === 'ONLINE') return '#0D9488'
      if (this.state.espStatus === 'OFFLINE') return '#E11D48'
      return '#F97316'
    },
    tempComfort() {
      if (this.state.temp === null) return 'Menunggu BLE'
      if (this.state.temp <= 24) return 'Sejuk'
      if (this.state.temp <= 29) return 'Nyaman'
      return 'Hangat'
    },
    dialDash() {
      const circ = 2 * Math.PI * 74
      const pct = this.state.temp === null ? 0.35 : Math.min(1, Math.max(0.08, (this.state.temp - 15) / 30))
      return (circ * pct).toFixed(1) + ' ' + circ.toFixed(1)
    },
    tempBars() {
      const src = this.state.tempSeries
      const fallback = [
        { t: 'T-5', v: 26.2 }, { t: 'T-4', v: 26.8 }, { t: 'T-3', v: 27.4 },
        { t: 'T-2', v: 28.0 }, { t: 'T-1', v: 27.6 }, { t: 'Now', v: this.state.temp !== null ? this.state.temp : 27.2 }
      ]
      const list = src.length >= 2 ? src.slice(-6) : fallback
      return list.map((pt, idx) => {
        const pct = Math.min(96, Math.max(18, Math.round(((pt.v - 15) / 30) * 100)))
        const isLast = idx === list.length - 1
        return { label: pt.t, pct, color: isLast ? '#F97316' : '#0D9488' }
      })
    },
    pipelineBars() {
      const total = Math.max(1, this.state.stats.total)
      const accPct = Math.round((this.state.stats.accepted / total) * 100)
      const rulePct = Math.round((this.state.stats.rulesFired / total) * 100)
      const rejPct = Math.round((this.state.stats.rejected / total) * 100)
      const humPct = this.state.hum !== null ? Math.min(100, Math.round(this.state.hum)) : 0
      return [
        { label: 'Diterima', pct: accPct || 8, display: accPct + '%', color: '#0D9488' },
        { label: 'Rule Jalan', pct: rulePct || 6, display: rulePct + '%', color: '#F59E0B' },
        { label: 'Ditolak', pct: rejPct || 4, display: rejPct + '%', color: '#F97316' },
        { label: 'Kelembapan', pct: humPct || 10, display: (this.state.hum !== null ? Math.round(this.state.hum) + '%' : '--'), color: '#0EA5E9' }
      ]
    },
    wavePoints() {
      const vals = this.state.tempSeries.length >= 3
        ? this.state.tempSeries.map(x => x.v)
        : [25.5, 26.4, 26.1, 27.8, 28.5, 27.4, 28.1]
      const min = Math.min.apply(null, vals) - 1.5
      const max = Math.max.apply(null, vals) + 1.5
      const span = Math.max(1, max - min)
      return vals.map((v, i) => ({
        x: Math.round((i / Math.max(1, vals.length - 1)) * 304) + 8,
        y: Math.round(62 - ((v - min) / span) * 48)
      }))
    },
    waveLinePath() {
      const pts = this.wavePoints
      if (!pts.length) return ''
      let d = 'M ' + pts[0].x + ' ' + pts[0].y
      for (let i = 1; i < pts.length; i++) {
        const prev = pts[i - 1], cur = pts[i]
        const cx = (prev.x + cur.x) / 2
        d += ' C ' + cx + ' ' + prev.y + ', ' + cx + ' ' + cur.y + ', ' + cur.x + ' ' + cur.y
      }
      return d
    },
    waveAreaPath() {
      const pts = this.wavePoints
      if (!pts.length) return ''
      return this.waveLinePath + ' L ' + pts[pts.length - 1].x + ' 74 L ' + pts[0].x + ' 74 Z'
    },
    wavePeak() {
      const pts = this.wavePoints
      let best = pts[0] || { x: 160, y: 30 }
      for (const p of pts) if (p.y < best.y) best = p
      return best
    },
    acTemp() {
      return (this.state.devices.ac && this.state.devices.ac.temp) ? this.state.devices.ac.temp : 24
    },
    deviceCards() {
      return [
        { key: 'lampu', label: 'Lampu Ruangan', hw: 'Relay Ch-1', iconOn: 'mdi-lightbulb-on', iconOff: 'mdi-lightbulb-outline', tone: 'coral', isOn: !!this.state.devices.lampu.on },
        { key: 'kipas', label: 'Kipas Angin', hw: 'Relay Ch-2', iconOn: 'mdi-fan', iconOff: 'mdi-fan-off', tone: 'teal', isOn: !!this.state.devices.kipas.on },
        { key: 'ac', label: 'AC Split (IR)', hw: 'IR KY-005', iconOn: 'mdi-snowflake', iconOff: 'mdi-power-standby', tone: 'ocean', isOn: !!this.state.devices.ac.on }
      ]
    },
    recentLogs() {
      return this.state.history.slice(0, 5)
    },
    filteredLogs() {
      const q = this.logQuery.trim().toLowerCase()
      return this.state.history.filter(it => {
        if (this.logFilter === 'ok' && it.hasil !== 'DITERIMA') return false
        if (this.logFilter === 'rule' && it.hasil !== 'RULE JALAN') return false
        if (this.logFilter === 'err' && it.hasil !== 'DITOLAK' && it.hasil !== 'ESP32 ERROR') return false
        if (!q) return true
        return [it.transkrip, it.detail, it.sumber, it.hasil, it.topic].join(' ').toLowerCase().includes(q)
      })
    },
    rejectedLogs() {
      return this.state.history.filter(it => it.hasil === 'DITOLAK' || it.hasil === 'ESP32 ERROR')
    }
  },
  watch: {
    'state.lastEvent': {
      handler(ev) {
        this.sending = false
        if (!ev || !ev.id) return
        if (!this.hydrated) {
          this.lastSeenEventId = ev.id
          this.hydrated = true
          return
        }
        if (ev.id !== this.lastSeenEventId) {
          this.lastSeenEventId = ev.id
          this.showToast(ev)
        }
      },
      immediate: true
    }
  },
  mounted() {
    setTimeout(() => { this.hydrated = true }, 700)
  },
  unmounted() {
    if (this.toastTimer) clearTimeout(this.toastTimer)
  },
  methods: {
    ringDash(pct) {
      const c = 2 * Math.PI * 25
      const p = Math.min(100, Math.max(0, pct)) / 100
      return (c * p).toFixed(1) + ' ' + c.toFixed(1)
    },
    miniRingDash(pct) {
      const c = 2 * Math.PI * 22
      const p = Math.min(100, Math.max(0, pct)) / 100
      return (c * p).toFixed(1) + ' ' + c.toFixed(1)
    },
    focusCommandInput() {
      this.activeTab = 'overview'
      this.$nextTick(() => {
        if (this.$refs.cmdInput) this.$refs.cmdInput.focus()
      })
    },
    submitCommand() {
      const txt = this.commandText.trim()
      if (!txt) return
      this.sending = true
      this.send({ payload: { uiAction: 'command', text: txt } })
      this.commandText = ''
      setTimeout(() => { this.sending = false }, 2500)
    },
    runScenario(txt) {
      this.sending = true
      this.send({ payload: { uiAction: 'command', text: txt } })
      setTimeout(() => { this.sending = false }, 2500)
    },
    toggleDevice(d) {
      const nextAction = d.isOn ? 'turn_off' : 'turn_on'
      const cmd = (d.key === 'ac' && nextAction === 'turn_on')
        ? ('ac|turn_on|' + this.acTemp)
        : (d.key + '|' + nextAction)
      this.send({ payload: { uiAction: 'manual', command: cmd } })
    },
    adjustAcTemp(delta) {
      const next = Math.min(30, Math.max(16, this.acTemp + delta))
      this.send({ payload: { uiAction: 'manual', command: 'ac|turn_on|' + next } })
    },
    clearAllRules() {
      this.send({ payload: { uiAction: 'clear_rules' } })
    },
    dismissToast() {
      if (this.toastTimer) clearTimeout(this.toastTimer)
      this.toast = null
    },
    showToast(ev) {
      if (this.toastTimer) clearTimeout(this.toastTimer)
      let tone = 'ok', color = '#0D9488', icon = this.resolveLogIcon(ev)
      let title = 'Perintah Diterima'
      let subtitle = ev.topic || ''

      if (ev.hasil === 'DITOLAK') {
        tone = 'err'; color = '#E11D48'; icon = 'mdi-shield-lock-outline'
        title = 'Diblokir Whitelist Keamanan'
        subtitle = (ev.transkrip && ev.transkrip !== '-' ? '"' + ev.transkrip + '" · ' : '') + (ev.reason || 'Akses ditolak')
      } else if (ev.hasil === 'ESP32 ERROR') {
        tone = 'err'; color = '#E11D48'; icon = 'mdi-alert-circle-outline'
        title = 'Peringatan ESP32'
        subtitle = this.cleanDetail(ev)
      } else if (ev.hasil === 'RULE JALAN') {
        tone = 'amber'; color = '#D97706'; icon = 'mdi-lightning-bolt'
        title = 'Aturan Otomatis Tereksekusi'
        subtitle = ev.target && ev.action
          ? this.capDevice(ev.target) + ' ' + (ev.action === 'turn_on' ? 'dinyalakan' : 'dimatikan') + ' · Notifikasi Blynk'
          : this.cleanDetail(ev)
      } else if (ev.hasil === 'DITERIMA' && ev.mode === 'conditional') {
        tone = 'amber'; color = '#D97706'; icon = 'mdi-timer-outline'
        title = 'Aturan Otomasi Ditambahkan'
        subtitle = this.capDevice(ev.target) + ' ' + (ev.action === 'turn_on' ? 'nyala' : 'mati') + (ev.kondisi ? ' · ' + ev.kondisi : '')
      } else if (ev.hasil === 'DITERIMA' && ev.target && ev.action) {
        title = this.capDevice(ev.target) + (ev.action === 'turn_on' ? ' Dinyalakan' : ' Dimatikan')
        subtitle = ev.target + ' → ' + ev.action + (ev.topic ? ' · ' + ev.topic : '')
      } else {
        tone = 'neutral'; color = '#64748B'; icon = 'mdi-information-outline'
        title = ev.hasil === 'INFO' ? 'Pembaruan Sistem' : (ev.hasil || 'Info')
        subtitle = this.cleanDetail(ev)
      }

      this.toast = { tone, color, icon, title, subtitle }
      this.toastTimer = setTimeout(() => { this.toast = null }, 3400)
    },
    toggleLogJson(k) {
      this.expandedLogs = Object.assign({}, this.expandedLogs, { [k]: !this.expandedLogs[k] })
    },
    primaryTitle(it) {
      if (it.transkrip && it.transkrip !== '-') return '"' + it.transkrip + '"'
      if (it.hasil === 'RULE JALAN') return 'Otomasi Rule Tereksekusi'
      if (it.sumber === 'dashboard') return 'Kontrol Sistem Dashboard'
      return it.detail || 'Event Sistem'
    },
    shortTitle(it) {
      if (it.transkrip && it.transkrip !== '-') return it.transkrip
      if (it.hasil === 'RULE JALAN') return 'Rule Tereksekusi'
      return it.detail || 'Aktivitas'
    },
    shortSub(it) {
      if (it.hasil === 'DITOLAK') return 'Diblokir Whitelist · Buzzer'
      if (it.target && it.action) return it.target + ' → ' + it.action
      return it.topic || it.sumber || 'ESP32'
    },
    cleanDetail(it) {
      if (it.reason) return it.reason
      return String(it.detail || '').replace(/\s*\[room\/[^\]]+\]\s*$/, '')
    },
    capDevice(s) {
      if (!s) return ''
      return s === 'ac' ? 'AC' : s.charAt(0).toUpperCase() + s.slice(1)
    },
    humanCondition(r) {
      const parts = String(r.kondisi || '').split(' ')
      const type = r.trigger_type || parts[0]
      const comp = r.comparator || parts[1] || ''
      const val  = r.trigger_value !== undefined ? r.trigger_value : parts[2]
      if (type === 'room_empty_sec') {
        const sec = Number(val)
        const dur = sec >= 60 && sec % 60 === 0 ? (sec / 60) + ' menit' : sec + ' detik'
        return 'Ruangan kosong ' + comp + ' ' + dur
      }
      if (type === 'temp_c') return 'Suhu ' + comp + ' ' + val + '°C'
      if (type === 'hum_pct') return 'Kelembapan ' + comp + ' ' + val + '%'
      return r.kondisi
    },
    pillClass(h) {
      if (h === 'DITERIMA') return 'pill-ok'
      if (h === 'RULE JALAN') return 'pill-amber'
      if (h === 'DITOLAK' || h === 'ESP32 ERROR') return 'pill-err'
      return 'pill-neutral'
    },
    dotColor(h) {
      if (h === 'DITERIMA') return '#0D9488'
      if (h === 'RULE JALAN') return '#D97706'
      if (h === 'DITOLAK' || h === 'ESP32 ERROR') return '#E11D48'
      return '#64748B'
    },
    squareTone(h) {
      if (h === 'DITERIMA') return 'tone-ok'
      if (h === 'RULE JALAN') return 'tone-amber'
      if (h === 'DITOLAK' || h === 'ESP32 ERROR') return 'tone-err'
      return 'tone-neutral'
    },
    statusLabel(h) {
      if (h === 'DITERIMA') return 'Diterima'
      if (h === 'DITOLAK') return 'Ditolak'
      if (h === 'RULE JALAN') return 'Rule Jalan'
      return h || 'Info'
    },
    resolveLogIcon(it) {
      if (it.hasil === 'DITOLAK') return 'mdi-shield-lock-outline'
      if (it.hasil === 'ESP32 ERROR') return 'mdi-alert-circle-outline'
      if (it.hasil === 'RULE JALAN') return 'mdi-lightning-bolt'
      if (it.target === 'lampu') return 'mdi-lightbulb-on-outline'
      if (it.target === 'kipas') return 'mdi-fan'
      if (it.target === 'ac') return 'mdi-snowflake'
      return 'mdi-check-circle-outline'
    },
    sourceLabel(s) {
      const m = {
        'suara-esp32': 'Voice ESP32',
        'dashboard-teks': 'Dashboard',
        'http-teks': 'HTTP API',
        'tombol-dashboard': 'Manual',
        'blynk-switch': 'Blynk',
        'blynk-teks': 'Blynk Teks',
        'esp32': 'ESP32',
        'dashboard': 'Sistem'
      }
      return m[s] || s || 'Sistem'
    }
  }
}
</script>

<style scoped>
/* ==================== SEAMLESS 3-COLUMN APP SHELL ==================== */
.sr-app {
  display: grid;
  grid-template-columns: 215px minmax(0, 1fr) 305px;
  width: 100%;
  min-height: 100vh;
  background: #ffffff;
  color: #18181b;
  font-family: 'Plus Jakarta Sans', 'Inter', -apple-system, BlinkMacSystemFont, 'Segoe UI', sans-serif;
}

/* ==================== LEFT NAVIGATION RAIL ==================== */
.sr-sidebar {
  background: #ffffff;
  padding: 26px 18px 22px;
  display: flex;
  flex-direction: column;
  border-right: 1px solid #f1f5f9;
}
.sr-brand {
  display: flex;
  align-items: center;
  gap: 10px;
  padding: 0 8px 28px;
  cursor: pointer;
}
.sr-brand-text {
  font-size: 19px;
  font-weight: 800;
  letter-spacing: -0.03em;
  color: #18181b;
}
.sr-brand-dot {
  color: #f97316;
}
.sr-nav {
  display: flex;
  flex-direction: column;
  gap: 6px;
}
.sr-nav-item {
  position: relative;
  display: flex;
  align-items: center;
  gap: 12px;
  width: 100%;
  padding: 11px 12px;
  border: none;
  background: transparent;
  border-radius: 12px;
  color: #71717a;
  font-size: 13.5px;
  font-weight: 600;
  cursor: pointer;
  transition: all 0.16s ease;
  text-align: left;
}
.sr-nav-item:hover {
  background: #f8fafc;
  color: #18181b;
}
.sr-nav-item.is-active {
  color: #0d9488;
  background: #f0fdfa;
}
.sr-nav-bar {
  position: absolute;
  right: -18px;
  top: 22%;
  bottom: 22%;
  width: 3.5px;
  border-radius: 99px;
  background: transparent;
}
.sr-nav-item.is-active .sr-nav-bar {
  background: #0d9488;
}
.sr-nav-badge {
  margin-left: auto;
  font-size: 11px;
  font-weight: 700;
  padding: 1px 7px;
  border-radius: 99px;
  background: #f1f5f9;
  color: #64748b;
}
.sr-nav-item.is-active .sr-nav-badge {
  background: #ccfbf1;
  color: #0f766e;
}
.sr-nav-badge.tone-danger {
  background: #ffe4e6;
  color: #e11d48;
}

.sr-side-card {
  margin-top: auto;
  background: linear-gradient(155deg, #0f766e 0%, #14b8a6 100%);
  border-radius: 18px;
  padding: 18px 16px;
  color: #ffffff;
  text-align: center;
  box-shadow: 0 12px 24px rgba(13, 148, 136, 0.22);
}
.sr-side-card-ico {
  width: 40px;
  height: 40px;
  border-radius: 12px;
  background: rgba(255, 255, 255, 0.2);
  display: flex;
  align-items: center;
  justify-content: center;
  margin: 0 auto 10px;
}
.sr-side-card-title {
  font-size: 14px;
  font-weight: 700;
}
.sr-side-card-sub {
  font-size: 11.5px;
  color: rgba(255, 255, 255, 0.85);
  margin: 4px 0 14px;
  line-height: 1.45;
}
.sr-side-card-btn {
  width: 100%;
  background: #ffffff;
  color: #0f766e;
  border: none;
  border-radius: 10px;
  padding: 8px 12px;
  font-size: 12px;
  font-weight: 700;
  cursor: pointer;
  transition: transform 0.14s;
}
.sr-side-card-btn:hover {
  transform: translateY(-1px);
}

/* ==================== CENTER WORKSPACE ==================== */
.sr-center {
  background: #f5f6fa;
  padding: 24px 28px 28px;
  display: flex;
  flex-direction: column;
  gap: 20px;
  min-width: 0;
}
.sr-topbar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 18px;
  flex-wrap: wrap;
}
.sr-page-title {
  margin: 0;
  font-size: 22px;
  font-weight: 800;
  letter-spacing: -0.02em;
  color: #18181b;
}
.sr-page-sub {
  font-size: 12.5px;
  color: #71717a;
  margin-top: 2px;
}

/* Seamless Pill Search / AI Command Bar (Ref 1) */
.sr-cmd-bar {
  display: flex;
  align-items: center;
  background: #ffffff;
  border-radius: 14px;
  padding: 5px 5px 5px 14px;
  width: 390px;
  max-width: 100%;
  box-shadow: 0 4px 18px rgba(15, 23, 42, 0.045);
}
.sr-cmd-ico {
  margin-right: 8px;
}
.sr-cmd-input {
  flex: 1;
  border: none;
  outline: none;
  background: transparent;
  font-size: 13px;
  color: #18181b;
  min-width: 0;
}
.sr-cmd-input::placeholder {
  color: #a1a1aa;
}
.sr-cmd-submit {
  width: 38px;
  height: 36px;
  border: none;
  border-radius: 11px;
  background: #0d9488;
  display: flex;
  align-items: center;
  justify-content: center;
  cursor: pointer;
  transition: background 0.15s, opacity 0.15s;
}
.sr-cmd-submit:hover:not(:disabled) {
  background: #0f766e;
}
.sr-cmd-submit:disabled {
  opacity: 0.45;
  cursor: not-allowed;
}

.sr-view-stack {
  display: flex;
  flex-direction: column;
  gap: 18px;
}

/* Soft Elevated Seamless Cards (NO harsh grey borders!) */
.sr-white-card {
  background: #ffffff;
  border-radius: 18px;
  padding: 20px;
  box-shadow: 0 6px 24px rgba(15, 23, 42, 0.035);
}

/* Row 1: KPI Ring Cards (Ref 1) */
.sr-kpi-grid {
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  gap: 16px;
}
.sr-kpi-card {
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 18px 20px;
}
.sr-kpi-title {
  font-size: 12.5px;
  font-weight: 600;
  color: #71717a;
}
.sr-kpi-num {
  font-size: 27px;
  font-weight: 800;
  letter-spacing: -0.02em;
  color: #18181b;
  margin: 4px 0 6px;
  line-height: 1.1;
}
.sr-kpi-denom {
  font-size: 15px;
  font-weight: 600;
  color: #a1a1aa;
}
.sr-kpi-trend {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  font-size: 11.5px;
  font-weight: 600;
}
.sr-trend-teal  { color: #0d9488; }
.sr-trend-amber { color: #d97706; }
.sr-trend-coral { color: #ea580c; }

.sr-ring-wrap {
  position: relative;
  width: 62px;
  height: 62px;
  flex-shrink: 0;
}
.sr-ring-svg {
  width: 100%;
  height: 100%;
  transform: rotate(-90deg);
}
.sr-ring-bg {
  fill: none;
  stroke: #f1f5f9;
  stroke-width: 5.5;
}
.sr-ring-fg {
  fill: none;
  stroke-width: 5.5;
  stroke-linecap: round;
  transition: stroke-dasharray 0.4s ease;
}
.sr-ring-txt {
  position: absolute;
  inset: 0;
  display: flex;
  align-items: center;
  justify-content: center;
  font-size: 12px;
  font-weight: 800;
}

/* Row 2: Climate Dial + Pipeline Metrics */
.sr-mid-grid {
  display: grid;
  grid-template-columns: 1.2fr 1fr;
  gap: 16px;
}
.sr-card-hdr {
  display: flex;
  align-items: flex-start;
  justify-content: space-between;
  gap: 10px;
  margin-bottom: 16px;
}
.sr-card-title {
  font-size: 15px;
  font-weight: 700;
  color: #18181b;
}
.sr-card-sub {
  font-size: 12px;
  color: #a1a1aa;
  margin-top: 2px;
}
.sr-soft-chip {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  font-size: 11.5px;
  font-weight: 700;
  padding: 5px 10px;
  border-radius: 99px;
}
.chip-teal  { background: #f0fdfa; color: #0f766e; }
.chip-muted { background: #f4f4f5; color: #71717a; }

.sr-climate-body {
  display: flex;
  align-items: center;
  gap: 20px;
  flex-wrap: wrap;
}
/* Layered Tactile Circular Dial (Ref 2) */
.sr-dial-outer {
  position: relative;
  width: 168px;
  height: 168px;
  border-radius: 50%;
  background: #f8fafc;
  box-shadow: inset 0 2px 10px rgba(15, 23, 42, 0.05), 0 8px 20px rgba(15, 23, 42, 0.04);
  display: flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
}
.sr-dial-svg {
  position: absolute;
  inset: 0;
  width: 100%;
  height: 100%;
}
.sr-dial-core {
  width: 112px;
  height: 112px;
  border-radius: 50%;
  background: linear-gradient(145deg, #0d9488 0%, #14b8a6 100%);
  box-shadow: 0 10px 24px rgba(13, 148, 136, 0.3);
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  color: #ffffff;
  z-index: 1;
}
.sr-dial-val {
  font-size: 24px;
  font-weight: 800;
  letter-spacing: -0.02em;
}
.sr-dial-lbl {
  font-size: 11px;
  color: rgba(255, 255, 255, 0.85);
  margin-top: 2px;
}

.sr-climate-side {
  flex: 1;
  min-width: 165px;
  display: flex;
  flex-direction: column;
  gap: 14px;
}
.sr-hum-row {
  display: flex;
  align-items: center;
  gap: 12px;
}
.sr-mini-ring {
  position: relative;
  width: 48px;
  height: 48px;
  flex-shrink: 0;
}
.sr-mini-ring-val {
  position: absolute;
  inset: 0;
  display: flex;
  align-items: center;
  justify-content: center;
  font-size: 11.5px;
  font-weight: 800;
  color: #0284c7;
}
.sr-hum-title { font-size: 13px; font-weight: 700; color: #18181b; }
.sr-hum-sub   { font-size: 11px; color: #a1a1aa; }

.sr-vbars-lbl {
  font-size: 11px;
  font-weight: 600;
  color: #a1a1aa;
  margin-bottom: 8px;
}
.sr-vbars {
  display: flex;
  align-items: flex-end;
  justify-content: space-between;
  gap: 8px;
  height: 76px;
}
.sr-vbar-col {
  flex: 1;
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 5px;
  height: 100%;
}
.sr-vbar-track {
  width: 7px;
  flex: 1;
  background: #f1f5f9;
  border-radius: 99px;
  display: flex;
  align-items: flex-end;
  overflow: hidden;
}
.sr-vbar-fill {
  width: 100%;
  border-radius: 99px;
  transition: height 0.35s ease;
}
.sr-vbar-t {
  font-size: 10px;
  color: #a1a1aa;
}

/* Horizontal Acquisition Meters + Wave (Ref 1) */
.sr-acq-list {
  display: flex;
  flex-direction: column;
  gap: 12px;
  margin-bottom: 16px;
}
.sr-acq-row {
  display: grid;
  grid-template-columns: 95px 1fr 36px;
  align-items: center;
  gap: 10px;
  font-size: 12px;
}
.sr-acq-name {
  display: flex;
  align-items: center;
  gap: 7px;
  color: #52525b;
  font-weight: 600;
}
.sr-acq-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
}
.sr-acq-track {
  height: 6px;
  background: #f1f5f9;
  border-radius: 99px;
  overflow: hidden;
}
.sr-acq-fill {
  height: 100%;
  border-radius: 99px;
  transition: width 0.35s ease;
}
.sr-acq-val {
  text-align: right;
  font-weight: 700;
  color: #18181b;
}
.sr-wave-box {
  background: #fafafa;
  border-radius: 14px;
  padding: 10px 12px 6px;
}
.sr-wave-hdr {
  display: flex;
  justify-content: space-between;
  font-size: 11px;
  font-weight: 600;
  color: #71717a;
  margin-bottom: 4px;
}
.sr-wave-meta { color: #a1a1aa; }
.sr-wave-svg {
  width: 100%;
  height: 60px;
  display: block;
}

/* Row 3: Quick Scenario Square Tiles (Ref 2) */
.sr-scen-hdr {
  display: flex;
  align-items: center;
  justify-content: space-between;
  margin-bottom: 10px;
}
.sr-scen-title { font-size: 13.5px; font-weight: 700; color: #18181b; }
.sr-scen-hint  { font-size: 11.5px; color: #a1a1aa; }
.sr-scen-grid {
  display: grid;
  grid-template-columns: repeat(5, minmax(0, 1fr));
  gap: 12px;
}
.sr-scen-tile {
  background: #ffffff;
  border: none;
  border-radius: 16px;
  padding: 15px 10px;
  display: flex;
  flex-direction: column;
  align-items: center;
  text-align: center;
  gap: 6px;
  cursor: pointer;
  box-shadow: 0 5px 18px rgba(15, 23, 42, 0.03);
  transition: transform 0.16s ease, box-shadow 0.16s ease;
}
.sr-scen-tile:hover {
  transform: translateY(-2px);
  box-shadow: 0 10px 24px rgba(13, 148, 136, 0.12);
}
.sr-scen-tile.is-danger:hover {
  box-shadow: 0 10px 24px rgba(225, 29, 72, 0.13);
}
.sr-scen-ico {
  width: 40px;
  height: 40px;
  border-radius: 12px;
  display: flex;
  align-items: center;
  justify-content: center;
}
.ico-teal   { background: #f0fdfa; color: #0d9488; }
.ico-danger { background: #fff1f2; color: #e11d48; }
.sr-scen-code {
  font-size: 11px;
  font-weight: 800;
  color: #71717a;
}
.sr-scen-name {
  font-size: 12px;
  font-weight: 700;
  color: #18181b;
  line-height: 1.25;
}

/* Clean Last Decision Strip */
.sr-last-strip {
  padding: 13px 18px;
}
.sr-last-main {
  display: flex;
  align-items: center;
  gap: 10px;
  flex-wrap: wrap;
}
.sr-last-quote {
  font-size: 13px;
  font-weight: 700;
  color: #18181b;
}
.sr-topic-pill {
  font-family: 'JetBrains Mono', Consolas, monospace;
  font-size: 11px;
  background: #f1f5f9;
  color: #0f766e;
  padding: 2px 8px;
  border-radius: 6px;
  font-weight: 600;
}
.sr-lat-pill {
  font-size: 11px;
  color: #a1a1aa;
}
.sr-json-link {
  margin-left: auto;
  border: none;
  background: transparent;
  color: #0d9488;
  font-size: 11.5px;
  font-weight: 700;
  cursor: pointer;
}
.sr-json-link:hover { text-decoration: underline; }
.sr-last-json {
  margin-top: 10px;
  background: #f8fafc;
  color: #334155;
  border-radius: 10px;
  padding: 10px 12px;
  font-family: 'JetBrains Mono', Consolas, monospace;
  font-size: 11.5px;
  white-space: pre-wrap;
  word-break: break-word;
}

/* ==================== FULL SUB-VIEWS (LOGS / RULES / SECURITY) ==================== */
.sr-full-panel {
  display: flex;
  flex-direction: column;
  gap: 16px;
  min-height: 520px;
}
.sr-panel-top {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  flex-wrap: wrap;
}
.sr-seg-tabs {
  display: inline-flex;
  background: #f4f4f5;
  padding: 4px;
  border-radius: 11px;
}
.sr-seg-btn {
  border: none;
  background: transparent;
  color: #71717a;
  font-size: 12px;
  font-weight: 700;
  padding: 6px 12px;
  border-radius: 8px;
  cursor: pointer;
}
.sr-seg-btn.is-on {
  background: #ffffff;
  color: #0d9488;
  box-shadow: 0 2px 6px rgba(15, 23, 42, 0.06);
}
.sr-mini-search {
  display: flex;
  align-items: center;
  gap: 6px;
  background: #f5f6fa;
  border-radius: 10px;
  padding: 7px 12px;
}
.sr-mini-search input {
  border: none;
  outline: none;
  background: transparent;
  font-size: 12.5px;
  width: 190px;
}
.sr-log-list {
  display: flex;
  flex-direction: column;
  gap: 10px;
  max-height: 520px;
  overflow-y: auto;
  padding-right: 4px;
}
.sr-log-row {
  display: flex;
  align-items: flex-start;
  gap: 12px;
  padding: 12px 14px;
  border-radius: 14px;
  background: #f9fafb;
}
.sr-log-row.is-rejected {
  background: #fff8f9;
}
.sr-log-sq {
  width: 36px;
  height: 36px;
  border-radius: 11px;
  display: flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
}
.tone-ok      { background: #ccfbf1; }
.tone-amber   { background: #fef3c7; }
.tone-err     { background: #ffe4e6; }
.tone-neutral { background: #f1f5f9; }
.sr-log-body { flex: 1; min-width: 0; }
.sr-log-line1 {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  margin-bottom: 5px;
}
.sr-log-primary { font-size: 13.5px; font-weight: 700; color: #18181b; }
.sr-log-right { display: flex; align-items: center; gap: 8px; }
.sr-log-time { font-size: 11.5px; color: #a1a1aa; font-weight: 600; }
.sr-log-meta {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}
.sr-meta-tag {
  font-size: 11px;
  font-weight: 600;
  color: #52525b;
  background: #ffffff;
  padding: 2px 8px;
  border-radius: 6px;
}
.sr-meta-act { font-size: 12px; font-weight: 600; color: #0f766e; }
.sr-meta-reason { font-size: 12px; color: #be123c; font-weight: 500; }

/* Rules & Security Panels */
.sr-danger-btn {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  background: #fff1f2;
  color: #e11d48;
  border: none;
  border-radius: 10px;
  padding: 8px 13px;
  font-size: 12px;
  font-weight: 700;
  cursor: pointer;
}
.sr-danger-btn:disabled { opacity: 0.45; cursor: not-allowed; }
.sr-preset-row, .sr-attack-row {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}
.sr-preset-lbl { font-size: 12px; font-weight: 600; color: #71717a; }
.sr-preset-chip {
  border: none;
  background: #f0fdfa;
  color: #0f766e;
  font-size: 12px;
  font-weight: 600;
  padding: 6px 11px;
  border-radius: 9px;
  cursor: pointer;
}
.sr-attack-btn {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  border: none;
  background: #fff1f2;
  color: #be123c;
  font-size: 12px;
  font-weight: 700;
  padding: 7px 12px;
  border-radius: 9px;
  cursor: pointer;
}
.sr-rules-grid {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(280px, 1fr));
  gap: 12px;
}
.sr-rule-card {
  background: #f8fafc;
  border-radius: 14px;
  padding: 14px;
}
.sr-rule-hdr {
  display: flex;
  align-items: center;
  gap: 8px;
  margin-bottom: 10px;
}
.sr-rule-num {
  font-size: 11px;
  font-weight: 800;
  background: #ccfbf1;
  color: #0f766e;
  padding: 2px 8px;
  border-radius: 6px;
}
.sr-rule-raw {
  font-family: 'JetBrains Mono', Consolas, monospace;
  font-size: 11px;
  color: #71717a;
  margin-right: auto;
}
.sr-rule-flow {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}
.sr-rule-pill {
  font-size: 12px;
  padding: 5px 10px;
  border-radius: 8px;
  background: #ffffff;
  color: #18181b;
}
.sr-wl-grid {
  display: grid;
  grid-template-columns: repeat(4, minmax(0, 1fr));
  gap: 12px;
  margin-bottom: 16px;
}
.sr-wl-item {
  background: #f5f6fa;
  border-radius: 12px;
  padding: 12px;
}
.sr-wl-lbl { font-size: 11px; color: #71717a; font-weight: 600; }
.sr-wl-val { font-size: 13px; font-weight: 800; color: #18181b; margin-top: 4px; }

.sr-empty-box {
  margin: auto 0;
  text-align: center;
  padding: 46px 20px;
}
.sr-empty-ttl { font-size: 15px; font-weight: 700; color: #3f3f46; margin-top: 8px; }
.sr-empty-sub { font-size: 12.5px; color: #a1a1aa; margin-top: 4px; }

/* Semantic Pills */
.sr-pill {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  font-size: 11px;
  font-weight: 700;
  padding: 3px 9px;
  border-radius: 99px;
}
.sr-dot { width: 6px; height: 6px; border-radius: 50%; }
.pill-ok      { background: #f0fdfa; color: #0f766e; }
.pill-amber   { background: #fffbeb; color: #b45309; }
.pill-err     { background: #fff1f2; color: #be123c; }
.pill-neutral { background: #f4f4f5; color: #52525b; }

/* ==================== RIGHT PANEL (REF 1 + REF 2) ==================== */
.sr-right {
  background: #ffffff;
  padding: 26px 22px;
  display: flex;
  flex-direction: column;
  gap: 24px;
  border-left: 1px solid #f1f5f9;
}
.sr-hub-profile {
  display: flex;
  flex-direction: column;
  align-items: center;
  text-align: center;
  padding-bottom: 6px;
}
.sr-hub-avatar {
  position: relative;
  width: 68px;
  height: 68px;
  border-radius: 50%;
  background: #f0fdfa;
  display: flex;
  align-items: center;
  justify-content: center;
  margin-bottom: 10px;
}
.sr-hub-avatar.hub-offline { background: #fff1f2; }
.sr-hub-avatar.hub-standby { background: #fff7ed; }
.sr-hub-status-dot {
  position: absolute;
  bottom: 3px;
  right: 3px;
  width: 13px;
  height: 13px;
  border-radius: 50%;
  border: 2.5px solid #ffffff;
}
.sr-hub-name {
  font-size: 15.5px;
  font-weight: 800;
  color: #18181b;
}
.sr-hub-sub {
  font-size: 12px;
  color: #71717a;
  margin-top: 2px;
}
.sr-hub-loc {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  font-size: 11.5px;
  font-weight: 600;
  color: #0f766e;
  margin-top: 5px;
}

.sr-right-sec-hdr {
  display: flex;
  align-items: center;
  justify-content: space-between;
  margin-bottom: 12px;
}
.sr-right-sec-title {
  font-size: 14.5px;
  font-weight: 800;
  color: #18181b;
}
.sr-mini-add {
  border: none;
  background: #0d9488;
  color: #ffffff;
  font-size: 11px;
  font-weight: 700;
  padding: 4px 10px;
  border-radius: 8px;
  cursor: pointer;
}
.sr-bell-btn {
  border: none;
  background: transparent;
  cursor: pointer;
  padding: 4px;
  border-radius: 8px;
}
.sr-bell-btn:hover { background: #f4f4f5; }

/* Signature Solid Active Toggle Cards (Ref 1 + Ref 2) */
.sr-dev-stack {
  display: flex;
  flex-direction: column;
  gap: 11px;
}
.sr-dev-card {
  display: flex;
  flex-direction: column;
  gap: 10px;
  padding: 13px 14px;
  border-radius: 16px;
  cursor: pointer;
  transition: transform 0.15s ease, box-shadow 0.15s ease, background 0.2s ease;
}
.sr-dev-main-row {
  display: flex;
  align-items: center;
  gap: 12px;
  width: 100%;
}
.sr-ac-bar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  background: rgba(255, 255, 255, 0.22);
  border-radius: 11px;
  padding: 5px 7px;
}
.sr-dev-card.is-off .sr-ac-bar {
  background: #ffffff;
}
.sr-ac-step {
  width: 28px;
  height: 26px;
  border: none;
  border-radius: 8px;
  background: rgba(255, 255, 255, 0.28);
  color: inherit;
  font-size: 16px;
  font-weight: 800;
  line-height: 1;
  cursor: pointer;
  display: flex;
  align-items: center;
  justify-content: center;
}
.sr-dev-card.is-off .sr-ac-step {
  background: #f1f5f9;
  color: #334155;
}
.sr-ac-step:disabled {
  opacity: 0.35;
  cursor: not-allowed;
}
.sr-ac-readout {
  display: flex;
  align-items: baseline;
  gap: 6px;
  font-size: 13px;
}
.sr-ac-readout span {
  font-size: 11px;
  opacity: 0.8;
}
.sr-dev-card:hover {
  transform: translateY(-1px);
}
.sr-dev-card.is-off {
  background: #f4f6f9;
  color: #18181b;
}
.sr-dev-card.is-on.tone-coral {
  background: linear-gradient(135deg, #fb923c 0%, #f97316 100%);
  color: #ffffff;
  box-shadow: 0 10px 22px rgba(249, 115, 22, 0.25);
}
.sr-dev-card.is-on.tone-teal {
  background: linear-gradient(135deg, #14b8a6 0%, #0d9488 100%);
  color: #ffffff;
  box-shadow: 0 10px 22px rgba(13, 148, 136, 0.25);
}
.sr-dev-card.is-on.tone-ocean {
  background: linear-gradient(135deg, #0ea5e9 0%, #0284c7 100%);
  color: #ffffff;
  box-shadow: 0 10px 22px rgba(2, 132, 199, 0.25);
}
.sr-dev-ico-box {
  width: 40px;
  height: 40px;
  border-radius: 12px;
  background: rgba(255, 255, 255, 0.22);
  display: flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
}
.sr-dev-card.is-off .sr-dev-ico-box {
  background: #ffffff;
}
.sr-dev-meta { flex: 1; min-width: 0; }
.sr-dev-label { font-size: 13.5px; font-weight: 700; }
.sr-dev-hw { font-size: 11px; opacity: 0.82; margin-top: 1px; }

/* Smooth Pill Toggle Switch */
.sr-switch {
  width: 40px;
  height: 22px;
  border-radius: 99px;
  background: #d4d4d8;
  padding: 3px;
  display: flex;
  align-items: center;
  transition: background 0.2s;
  flex-shrink: 0;
}
.sr-switch.is-checked {
  background: rgba(255, 255, 255, 0.34);
  justify-content: flex-end;
}
.sr-switch-thumb {
  width: 16px;
  height: 16px;
  border-radius: 50%;
  background: #ffffff;
  box-shadow: 0 1px 4px rgba(0, 0, 0, 0.16);
}

/* Clean Reminders-Style Activity Feed (Ref 1 Bottom Right) */
.sr-right-feed-sec {
  flex: 1;
  display: flex;
  flex-direction: column;
  min-height: 0;
}
.sr-rem-list {
  display: flex;
  flex-direction: column;
  gap: 13px;
  overflow-y: auto;
}
.sr-rem-item {
  display: flex;
  align-items: center;
  gap: 11px;
  cursor: pointer;
  padding: 4px;
  border-radius: 11px;
  transition: background 0.14s;
}
.sr-rem-item:hover { background: #f8fafc; }
.sr-rem-sq {
  width: 36px;
  height: 36px;
  border-radius: 11px;
  display: flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
}
.sr-rem-text { flex: 1; min-width: 0; }
.sr-rem-title {
  font-size: 12.5px;
  font-weight: 700;
  color: #18181b;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}
.sr-rem-sub {
  font-size: 11px;
  color: #71717a;
  margin-top: 1px;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}
.sr-rem-time {
  font-size: 11px;
  color: #a1a1aa;
  font-weight: 600;
  flex-shrink: 0;
}
.sr-rem-empty {
  font-size: 12px;
  color: #a1a1aa;
  background: #f8fafc;
  padding: 14px;
  border-radius: 12px;
  text-align: center;
  line-height: 1.5;
}

/* ==================== FLOATING ROUNDED-RECTANGLE TOAST ==================== */
.sr-toast {
  position: fixed;
  bottom: 24px;
  left: 50%;
  transform: translateX(-50%);
  z-index: 9999;
  display: flex;
  align-items: center;
  gap: 12px;
  min-width: 320px;
  max-width: 480px;
  background: rgba(255, 255, 255, 0.96);
  backdrop-filter: blur(12px);
  border-radius: 16px;
  padding: 11px 14px;
  box-shadow: 0 14px 36px rgba(15, 23, 42, 0.12), 0 2px 8px rgba(15, 23, 42, 0.05);
  border: 1px solid #eef2f6;
}
.sr-toast.toast-ok    { border-color: #ccfbf1; }
.sr-toast.toast-amber { border-color: #fef3c7; }
.sr-toast.toast-err   { border-color: #ffe4e6; }
.sr-toast-ico {
  width: 36px;
  height: 36px;
  border-radius: 11px;
  display: flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
}
.sr-toast-body {
  flex: 1;
  min-width: 0;
}
.sr-toast-title {
  font-size: 13px;
  font-weight: 700;
  color: #18181b;
  line-height: 1.3;
}
.sr-toast-sub {
  font-size: 11.5px;
  color: #71717a;
  margin-top: 2px;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}
.sr-toast-close {
  width: 26px;
  height: 26px;
  border: none;
  border-radius: 8px;
  background: transparent;
  display: flex;
  align-items: center;
  justify-content: center;
  cursor: pointer;
  flex-shrink: 0;
  transition: background 0.14s;
}
.sr-toast-close:hover {
  background: #f4f4f5;
}
.sr-toast-anim-enter-active,
.sr-toast-anim-leave-active {
  transition: opacity 0.22s ease, transform 0.22s ease;
}
.sr-toast-anim-enter-from,
.sr-toast-anim-leave-to {
  opacity: 0;
  transform: translate(-50%, 14px) scale(0.97);
}

/* Responsive collapse below 1120px */
@media (max-width: 1120px) {
  .sr-app { grid-template-columns: 72px minmax(0, 1fr) 280px; }
  .sr-brand-text, .sr-nav-lbl, .sr-nav-badge, .sr-side-card { display: none; }
  .sr-nav-item { justify-content: center; padding: 12px; }
  .sr-mid-grid { grid-template-columns: 1fr; }
}
@media (max-width: 860px) {
  .sr-app { grid-template-columns: 1fr; }
  .sr-sidebar { display: none; }
  .sr-kpi-grid, .sr-scen-grid, .sr-wl-grid { grid-template-columns: repeat(2, 1fr); }
}
</style>
