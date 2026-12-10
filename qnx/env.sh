# Source from Git Bash / Linux to use the QNX SDP 8.0 toolchain:
#   . qnx/env.sh            (uses $QNX_BASE, or ~/qnx800 by default)
QNX_BASE="${QNX_BASE:-$HOME/qnx800}"
case "$(uname -s)" in
  MINGW*|MSYS*|CYGWIN*) HOSTDIR=win64/x86_64 ;;
  Darwin*) HOSTDIR=darwin/x86_64 ;;
  *) HOSTDIR=linux/x86_64 ;;
esac
export QNX_BASE
export QNX_TARGET="$QNX_BASE/target/qnx"
export QNX_HOST="$QNX_BASE/host/$HOSTDIR"
export QNX_CONFIGURATION="$HOME/.qnx"
export QNX_CONFIGURATION_EXCLUSIVE="$HOME/.qnx"
export PATH="$QNX_HOST/usr/bin:$QNX_BASE/host/common/bin:$PATH"
command -v qcc >/dev/null && echo "QNX SDP: $(qcc -V 2>&1 | head -1)" || echo "qcc not found under $QNX_BASE"
