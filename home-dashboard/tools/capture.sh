#!/usr/bin/env bash
# Saves real responses from the four data sources into test/fixtures/, so the
# parsers are tested against what the services actually send.
#
#   tools/capture.sh          capture everything (asks for the UniFi API key)
#   tools/capture.sh public   only the sources that need no key (RD4, weather, prices)
#   tools/capture.sh outage   only the UniFi health, saved as the "KPN down" case:
#                             unplug KPN (WAN2), wait a minute, then run this.
#
# The key is read without echo and only sent to the gateway. The responses
# contain no secrets, so the fixtures can be committed.
set -euo pipefail
cd "$(dirname "$0")/.."
out=test/fixtures
mkdir -p "$out"

UNIFI_HOST="${UNIFI_HOST:-192.168.1.1}"
POSTCODE="6466+GW"
HOUSE=36
LAT=50.8579
LON=6.0092

unifi() {
    local file="$1" key
    read -r -s -p "UniFi API key: " key; echo
    curl -sSk --fail -H "X-API-KEY: $key" -H "Accept: application/json" \
        "https://$UNIFI_HOST/proxy/network/api/s/default/stat/health" -o "$out/$file"
    echo "wrote $out/$file"
}

if [[ "${1:-}" == "outage" ]]; then
    unifi unifi_health_kpn_down.json
    exit 0
fi

year=$(date +%Y)
for y in "$year" $((year + 1)); do
    curl -sS --fail "https://data.rd4.nl/api/v1/waste-calendar?postal_code=$POSTCODE&house_number=$HOUSE&house_number_extension=&year=$y" \
        -o "$out/rd4_$y.json"
    echo "wrote $out/rd4_$y.json"
done

curl -sS --fail "https://api.open-meteo.com/v1/forecast?latitude=$LAT&longitude=$LON&current=temperature_2m,weather_code&daily=weather_code,temperature_2m_max,temperature_2m_min&timezone=Europe%2FAmsterdam&forecast_days=1" \
    -o "$out/weather.json"
echo "wrote $out/weather.json"

curl -sS --fail "https://www.dynamisch-tarief.nl/api/stroom/kwartierprijzen?uren=12" -o "$out/prices.json"
echo "wrote $out/prices.json"

if [[ "${1:-}" == "public" ]]; then
    echo "Done (UniFi skipped)."
    exit 0
fi

unifi unifi_health.json
echo "Done. Now unplug KPN, wait a minute, and run: tools/capture.sh outage"
