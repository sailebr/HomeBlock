Import("env")
import subprocess
try:
    revision = subprocess.check_output(["git", "rev-parse", "--short=12", "HEAD"], cwd=env.subst("$PROJECT_DIR"), text=True).strip()
    if subprocess.check_output(["git", "status", "--porcelain"], cwd=env.subst("$PROJECT_DIR"), text=True).strip():
        revision += "-dirty"
except (OSError, subprocess.CalledProcessError):
    revision = "sem-git"
env.Append(CPPDEFINES=[("HB_COMMIT_TOKEN", revision)])
