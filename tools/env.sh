# Sourced by the build scripts: they run on Linux and in Git Bash on Windows.
#   PY    a Python 3 that really runs (on Windows "python3" is often only the
#         Microsoft Store stub, and a fresh install is not on PATH yet);
#         set PYTHON to choose one yourself
#   JOBS  parallel compile jobs (default: half of the processors, at least 2)
#   ON_WINDOWS  1 in Git Bash / MSYS2, otherwise empty

case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) ON_WINDOWS=1 ;; *) ON_WINDOWS= ;; esac

find_python() {
  local p
  local list=("${PYTHON:-}" python3 python)
  if [ -n "$ON_WINDOWS" ] && [ -n "${LOCALAPPDATA:-}" ]; then
    list+=("$(cygpath -u "$LOCALAPPDATA")"/Programs/Python/Python3*/python.exe)
  fi
  for p in "${list[@]}"; do
    [ -n "$p" ] || continue
    if "$p" -c 'import sys; sys.exit(sys.version_info[0] != 3)' >/dev/null 2>&1; then
      echo "$p"; return 0
    fi
  done
  echo "Python 3 not found (set PYTHON=/path/to/python)" >&2
  return 1
}
PY=$(find_python) || exit 1

if [ -z "${JOBS:-}" ]; then
  JOBS=$(( $(nproc 2>/dev/null || echo 2) / 2 ))
  [ "$JOBS" -ge 2 ] || JOBS=2
fi
