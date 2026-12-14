#!/usr/bin/env bash
# Prints every tool MiniX needs and checks the setup rules from the plan.
# Compare the output with docs/versions.md. Exits 1 if anything needs fixing.
set -uo pipefail

problems=0
ok()   { printf '  ok    %-16s %s\n' "$1" "$2"; }
bad()  { printf '  FIX   %-16s %s\n' "$1" "$2"; problems=$((problems + 1)); }

version_of() {
    case "$1" in
        docker)   docker --version 2>/dev/null ;;
        minikube) minikube version --short 2>/dev/null ;;
        kubectl)  kubectl version --client 2>/dev/null | head -1 ;;
        helm)     helm version --short 2>/dev/null ;;
        java)     java -version 2>&1 | head -1 ;;
        ansible)  ansible --version 2>/dev/null | head -1 ;;
        python3)  python3 --version 2>/dev/null ;;
        git)      git --version 2>/dev/null ;;
    esac
}

echo "Tools"
for tool in docker minikube kubectl helm java ansible python3 git; do
    if command -v "$tool" >/dev/null 2>&1; then
        ok "$tool" "$(version_of "$tool")"
    else
        bad "$tool" "not installed"
    fi
done

if command -v ansible-galaxy >/dev/null 2>&1; then
    kc=$(ansible-galaxy collection list kubernetes.core 2>/dev/null | awk '/kubernetes.core/ {print $2}' | head -1)
    if [ -n "$kc" ]; then ok "kubernetes.core" "$kc"; else bad "kubernetes.core" "ansible-galaxy collection install kubernetes.core:==6.5.0"; fi
fi

echo
echo "Setup"
# Helm 4 is not supported by our Ansible collection.
if command -v helm >/dev/null 2>&1; then
    case "$(helm version --short 2>/dev/null)" in
        v3.*) ok "helm major" "3" ;;
        *)    bad "helm major" "need Helm 3 (Mac: brew install helm@3)" ;;
    esac
fi

# Maven uses JAVA_HOME, not the java on PATH.
if [ -n "${JAVA_HOME:-}" ] && [ -x "$JAVA_HOME/bin/java" ]; then
    jv=$("$JAVA_HOME/bin/java" -version 2>&1 | head -1)
    case "$jv" in
        *\"17.*) ok "JAVA_HOME" "$jv" ;;
        *)       bad "JAVA_HOME" "points to '$jv', need Java 17" ;;
    esac
else
    bad "JAVA_HOME" "not set (Maven needs it to point to Java 17)"
fi

autocrlf=$(git config --global core.autocrlf || true)
if [ "$autocrlf" = "input" ]; then ok "core.autocrlf" "input"; else bad "core.autocrlf" "run: git config --global core.autocrlf input"; fi

if [ -n "$(git config --global user.email || true)" ]; then
    ok "git user.email" "$(git config --global user.email)"
else
    bad "git user.email" "run: git config --global user.email <your GitHub email>"
fi

case "$(pwd)" in
    /mnt/*) bad "repo location" "clone into ~/code/minix inside WSL, not under /mnt/" ;;
    *)      ok "repo location" "$(pwd)" ;;
esac

if docker info >/dev/null 2>&1; then
    mem=$(docker info --format '{{.MemTotal}}')
    gb=$((mem / 1024 / 1024 / 1024))
    if [ "$gb" -ge 7 ]; then ok "docker memory" "${gb} GB"; else bad "docker memory" "${gb} GB, give Docker at least 8 GB"; fi
    ok "docker arch" "$(docker info --format '{{.Architecture}}')"
else
    bad "docker daemon" "not running (start Docker Desktop)"
fi

echo
if [ "$problems" -eq 0 ]; then
    echo "All good. Compare the versions above with docs/versions.md."
else
    echo "$problems thing(s) to fix."
    exit 1
fi
