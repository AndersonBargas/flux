# Security policy

Flux is a local-first SolarOS application: it does not open network
connections, create accounts, or send telemetry. The main risk surfaces are the
`.flux.tsv` parser and the C code that runs inside the SolarOS address space.

## Reporting a vulnerability

Please use GitHub's private vulnerability reporting:

1. Open the repository's **Security** tab.
2. Choose **Report a vulnerability**.
3. Include the affected version, a minimal reproduction, and the impact.

Do not open a public issue for a security report. I aim to acknowledge reports
within seven days.

## Supported versions

| Version | Supported |
| --- | --- |
| 1.x | Yes |

The firmware and native-module host are part of SolarOS, not this repository.
Report SolarOS runtime issues to the SolarOS maintainers as well when the issue
is not specific to Flux.

## Scope

- Parsing or handling a crafted `.flux.tsv` file.
- Memory-safety issues in the Flux module or its vendored u8g2 subset.
- Data loss or unsafe file replacement behavior.

Out of scope: attacks that require an already-compromised SolarOS firmware,
physical access to an unlocked device, or third-party build tooling.
