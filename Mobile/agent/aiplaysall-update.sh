#!/bin/bash
# AIPlaysAll: updates the agent of the phone. Run as root by the service aiplaysall-update (install-agent.sh writes
# it), which the agent starts when AIPlaysAll asks for an update (POST /v1/update); the user may start only that
# service, nothing else. The code it runs is the clone of root in /opt/aiplaysall, never a folder of the user.
#
# The commit: the agent writes it in ~/aiplaysall-agent/update-commit. That file is read as the user, and only 40 hex
# digits are taken from it; anything else (or no file) means the newest main. git checks the files against the commit.
#
# Only a commit of main: GitHub also hands out, through this repository, the commits of every fork of it (anyone can
# make one), so a commit that is not on main is not run as root. GitHub's API says whether main has it; when it does not
# (or cannot be asked), the newest main is used.
#
# Everything is in one function that is read whole before it runs: git changes this file while it runs.
main(){
  local REPO=/opt/aiplaysall
  local LOG=/var/log/aiplaysall-update.log
  local U="${AIPLAYSALL_USER:-}"
  if [ -z "$U" ] || [ "$U" = root ] || ! getent passwd "$U" >/dev/null; then
    echo "aiplaysall-update: AIPLAYSALL_USER is not a user" >&2
    return 1
  fi
  local H
  H="$(getent passwd "$U" | cut -d: -f6)"
  exec >"$LOG" 2>&1
  local REQUEST="$H/aiplaysall-agent/update-commit"
  local COMMIT
  COMMIT="$(sudo -u "$U" -H timeout 5 head -c 40 "$REQUEST" 2>/dev/null || true)"
  sudo -u "$U" -H rm -f "$REQUEST" 2>/dev/null || true
  echo "$COMMIT" | grep -Eq '^[0-9a-f]{40}$' || COMMIT=""
  if [ -n "$COMMIT" ]; then
    #  compare/<commit>...main: "ahead" or "identical" when the commit is in the history of main.
    local STATUS
    STATUS="$(curl -fsS --max-time 30 -H "Accept: application/vnd.github+json" \
      "https://api.github.com/repos/MajorLOL/AIPlaysAll/compare/$COMMIT...main?per_page=1" 2>/dev/null \
      | python3 -I -c 'import json, sys; print(json.load(sys.stdin).get("status", ""))' 2>/dev/null || true)"
    if [ "$STATUS" != ahead ] && [ "$STATUS" != identical ]; then
      echo "$COMMIT is not a commit of main of AIPlaysAll (GitHub says: ${STATUS:-no answer}): the newest main is used."
      COMMIT=""
    fi
  fi
  echo "== $(date) update of the agent to ${COMMIT:-the newest main} =="
  local RESULT=0
  git -C "$REPO" fetch --depth 1 origin "${COMMIT:-main}" \
    && git -C "$REPO" checkout --detach --force FETCH_HEAD \
    && { [ -z "$COMMIT" ] || [ "$(git -C "$REPO" rev-parse HEAD)" = "$COMMIT" ]; } \
    && AIPLAYSALL_USER="$U" AIPLAYSALL_HIDE_TOKEN=1 bash "$REPO/Mobile/agent/install-agent.sh" </dev/null || RESULT=$?
  echo "== $(date) done ($RESULT) =="
  return "$RESULT"
}
main "$@"
exit $?
