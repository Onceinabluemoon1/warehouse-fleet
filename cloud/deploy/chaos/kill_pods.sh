#!/usr/bin/env bash
#deletes one random consumer pod every INTERVAL seconds, COUNT times; not yet run against a real cluster
set -euo pipefail
INTERVAL="${1:-10}"
COUNT="${2:-6}"
for _ in $(seq "$COUNT"); do
  pod="$(kubectl get pods -l app=telemetry-consumer -o name | shuf -n 1)"
  echo "$(date +%T) deleting $pod"
  kubectl delete "$pod" --grace-period=0 --force
  sleep "$INTERVAL"
done
