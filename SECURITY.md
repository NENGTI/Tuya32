# Security Policy

## Credential Hygiene

- **Never commit** `secrets.h`, `tuya-raw.json`, `devices.json`, or any 16-character `local_key` to version control.
- `Tuya32` never transmits `local_key`s or session keys to external servers, and logging callbacks (`TuyaDevice::setLogCallback`) must never print key material.
- If you accidentally commit a `local_key` or Wi-Fi password to Git:
  1. **Rotate the secret immediately** (re-pair the Tuya device in Smart Life to generate a new `local_key`, or change your Wi-Fi password).
  2. **Rewrite Git history** using `git filter-repo` or BFG Repo-Cleaner before pushing or making the repository public.

## Reporting a Vulnerability

If you discover a security issue (e.g., buffer overflow in packet parsing, cryptographic flaw, or key leakage):

1. **Do not** open a public GitHub issue with exploit details.
2. Contact the maintainers privately via GitHub Security Advisories (or your designated security contact email) with:
   - Affected file(s) and protocol version (`3.3` or `3.5`).
   - Steps to reproduce or a sanitized packet fixture.
