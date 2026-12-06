# Metasploitable 2 — From Enumeration to Root

**Infrastructure penetration testing · Web application security · Linux exploitation**

I approached Metasploitable 2 as a small infrastructure assessment, rather than a race to get a root shell. Once I had an initial foothold, I wanted to know how many independent routes led to the same host, which services actually ran as root, and whether the web application exposed data beyond its own database.

The results were more interesting than a single successful exploit: four distinct Metasploit paths reached root, two others gave me service-account access, and a SQL injection exposed database metadata with administrative privileges. An exposed shell and a VNC desktop also provided privileged access independently of Metasploit.

**Environment:** Metasploitable 2 (Ubuntu 8.04, Linux 2.6.24, x86) · Kali Linux · authorized local lab · November 2026. Network identifiers and sensitive session details are omitted from the published evidence.

## Reconnaissance

I started with Nmap to establish what was reachable, then used targeted enumeration to understand the services behind the ports. The first scan already suggested that the host had a much larger attack surface than it needed.

![Selected Nmap service fingerprints](assets/evidence/service-inventory.png)

The most useful leads were the old FTP and Samba versions, a Java RMI registry, the two database servers and an exposed command shell. Apache and Tomcat gave me a separate application surface to investigate.

| Surface | Services observed |
|---|---|
| File sharing and transfer | FTP (21, 2121), SMB (139, 445), NFS/RPC (111, 2049) |
| Remote access | SSH (22), Telnet (23), r-services (512–514), shell (1524), VNC (5900), X11 (6000) |
| Application and middleware | HTTP (80), Java RMI (1099), DistCC (3632), IRC (6667, 6697), AJP (8009), Tomcat (8180), Ruby DRb (8787) |
| Databases | MySQL (3306), PostgreSQL (5432) |
| Infrastructure | SMTP (25), DNS (53) |

Nmap identified additional dynamic RPC/RMI endpoints. Their port assignments varied between scans. I treated the version fingerprints as leads, not as proof of exploitation. For example, BIND disclosed its version but refused the zone transfer, and the SMTP capability list did not establish an open relay.

## Initial access — FTP

The first successful compromise came from vsftpd 2.3.4. Anonymous FTP access had already been confirmed, but the more serious issue was the backdoor in the compromised distribution of this release.

My initial Metasploit run failed at option validation. After reviewing the module and correcting its configuration, I obtained a command shell. The useful evidence was not the success banner, but the identity returned by the target:

```text
uid=0(root) gid=0(root)
```

![Identity and hostname returned by the FTP shell](assets/evidence/ftp-root.png)

There was no separate privilege escalation here. The vulnerable service already provided a root execution context. At this point I had met the initial objective, but stopping would have missed several equally serious weaknesses.

## Beyond the first shell

### Samba — a second route to root

SMB enumeration identified Samba 3.0.20-Debian, disabled signing and a guest-accessible temporary share. I could list its contents without credentials. The scanner also reported write permissions, although I did not independently establish an arbitrary write.

The username-mapping vulnerability was a separate finding: the Metasploit test produced another command shell as root.

![Root identity from the Samba session](assets/evidence/samba-root.png)

This distinction matters. Guest access is an authorization issue; remote command execution through the username-mapping feature is a much more direct compromise of the operating system. Fixing share permissions alone would not be enough.

### UnrealIRCd — a positive check wasn't enough

The IRC service took more troubleshooting. Several attempts reported that the target appeared vulnerable, but no interactive session was created. I did not count those attempts as successful. A subsequent run produced a shell and returned UID 0, which established the impact.

![Confirmed IRC root shell](assets/evidence/irc-root.png)

A failed payload or callback does not establish that a vulnerability is absent. Equally, a positive module check does not establish that code execution worked. I needed evidence of the execution context to close the finding.

### Java RMI — root inside the JVM

The exposed Java RMI registry provided a fourth route. This time the result was a Java Meterpreter session. I checked the platform and account, then cross-checked the identity in a native shell. Both indicated root.

![Java Meterpreter platform and native root identity](assets/evidence/java-rmi-root.png)

The important issue was the combination of an exposed remote execution surface and a privileged JVM. The RMI test was later repeated successfully; I count it as one vulnerability path rather than two findings.

### No additional exploit required

Two other services made the host even easier to compromise. The exposed shell on TCP 1524 returned root directly, and VNC displayed a desktop containing a root terminal. VNC advertised authentication, so I do not describe this as an authentication bypass. The independent X11 connection was denied.

![Direct root shell](assets/evidence/direct-root-shell.png)

![Root terminal observed through VNC](assets/evidence/vnc-root-desktop.png)

## Database and management services

I wanted to see whether all execution paths automatically inherited root privileges. PostgreSQL and Tomcat were a useful counterexample.

PostgreSQL 8.3.1 accepted weak lab credentials and the subsequent execution test established an x86 Meterpreter session. Its account was `postgres`, not root. Tomcat 5.5 Manager also accepted weak credentials; the deployment test resulted in a Java Meterpreter session associated with `tomcat55`. The module reported undeployment of the temporary application, though I did not independently verify full cleanup.

![PostgreSQL execution context](assets/evidence/postgres-context.png)

![Tomcat Java execution environment](assets/evidence/tomcat-context.png)

MySQL was a separate authentication finding. A legacy TLS incompatibility initially prevented access, but a later test confirmed that the database accepted remote administrative access without a password. Seven databases were visible. That was SQL administrative access, not a Linux root shell.

![MySQL database inventory](assets/evidence/mysql-databases.png)

NFS also exposed the root filesystem to unrestricted clients. I verified the directory structure through a read-only mount; I did not test modifications to protected files. SSH and Telnet accepted the lab account, but neither login established root. The SSH client initially rejected obsolete host-key algorithms, and Telnet used unencrypted transport.

![RPC inventory and NFS export](assets/evidence/nfs-export.png)

## Web application testing — DVWA

The HTTP assessment started with WhatWeb, curl, Gobuster and Nikto. Apache 2.2.8 and PHP 5.2.4 were exposed, with reachable diagnostic content and WebDAV capabilities. Nikto reported 31 items after 8,205 requests. I treated those as review candidates rather than 31 independently verified vulnerabilities.

The strongest web finding was SQL injection in DVWA's `id` GET parameter. My first sqlmap run found nothing; the request did not carry the actual authenticated session. Once the session context was corrected, the Low-security test identified four injection techniques across 194 HTTP requests:

| Technique | Evidence |
|---|---|
| Boolean-based blind | Different application responses |
| Error-based | Database error behavior |
| Time-based blind | Controlled response delay |
| UNION-based | Two-column result-set manipulation |

The current schema was `dvwa`. Enumeration returned seven database names, two tables in DVWA, six columns in the `users` table and five user records. The application database account was reported as DBA.

![DVWA schema and table names](assets/evidence/dvwa-tables.png)

![Record count returned by the assessment](assets/evidence/dvwa-record-count.png)

![Database administrative privilege check](assets/evidence/dvwa-dba.png)

The last result changes the impact considerably: the flaw was not limited to a query in an otherwise restricted application account. Excessive database privileges widened the potential data exposure. I have not included user-record contents, password hashes or reusable session tokens, and I did not establish operating-system execution through this SQL injection.

Other web tests had more limited results. DVWA's High-security command execution page rejected the supplied invalid input. WebDAV advertised extended methods, but unauthorized writes were not demonstrated. Mutillidae was reachable, although no specific vulnerability there was independently validated. A heuristic XSS warning also remained unconfirmed.

## Post-exploitation — checking the actual privileges

![Historical Metasploit session inventory, connection details removed](assets/evidence/session-summary.png)

| Entry point | Session(s) | Verified identity |
|---|---|---|
| vsftpd | 1 | `root` |
| Samba | 2 | `root` |
| UnrealIRCd | 3 | `root` |
| Java RMI | 4, 7 | `root` |
| PostgreSQL | 5 | `postgres` |
| Tomcat | 6 | `tomcat55` |

I used identity and platform checks to distinguish ordinary command shells, Java Meterpreter and native x86 Meterpreter. Some native Linux commands were unsupported in the Java session, which limited the later enumeration. No separate privilege escalation, persistence, lateral movement or credential cracking is claimed. The captured session list is historical, not evidence of currently active sessions.

## Where the tests stopped

Not everything worked, and not every open service became a finding.

| Test | Outcome |
|---|---|
| DistCC | Shell errors returned; no usable session established |
| Ruby DRb | Service identified; requested module could not load |
| Samba symlink traversal | Attempt stopped at option validation |
| X11 | Unauthorized connection refused |
| DNS AXFR | Transfer failed |
| ProFTPD, AJP, r-services | Identified; exploitation not established |

I left these as incomplete or negative tests. A professional assessment should show the difference between what was suspected, what was attempted and what was actually proven.

## Security impact and remediation

| Priority | Observed exposure | Recommended action |
|---|---|---|
| Critical | Multiple independent root execution paths | Remove compromised services, rebuild from trusted sources and restrict remote interfaces |
| Critical | Direct root shell and privileged remote desktop | Remove the shell; restrict VNC and eliminate root desktop sessions |
| Critical | Passwordless MySQL administration and privileged SQL injection | Remove remote administrative access, enforce least privilege and parameterize queries |
| High | PostgreSQL and Tomcat service-account execution | Replace weak credentials and restrict deployment/administration capabilities |
| High | Guest SMB, unrestricted NFS and legacy remote access | Restrict exports and ACLs; remove plaintext and obsolete protocols |
| Review | Diagnostics, directory indexing and HTTP configuration | Reduce disclosure, disable unused methods and review security headers |

These are qualitative priorities for the observed lab impact, not computed CVSS scores. No hardened-clone retest was performed.

## Companion automation

The repository also contains four small utilities for the repeatable parts of an assessment: collecting evidence hashes, normalizing scan results, inspecting binary metadata and comparing a baseline with a retest. They work on local files rather than automating compromise. The example inputs are synthetic, not historical evidence.

| Language | Utility |
|---|---|
| Bash | [Evidence manifest](tools/evidence_manifest.sh) |
| Python | [Nmap XML inventory parser](tools/nmap_inventory.py) |
| C | [ELF header inspector](tools/elf_inspect.c) |
| C++ | [Service inventory diff](tools/inventory_diff.cpp) |

Build and validate the utilities with `make test`, or run the local demonstration with `make demo`. See [tool documentation](tools/README.md) for usage and limitations.

## Takeaway

The most valuable part of this assessment was not getting root on a machine designed to be vulnerable. It was learning to follow each lead independently, troubleshoot unsuccessful attempts, validate privileges instead of assuming them, and document the actual security boundary that failed.

A single patch would not have secured this host. The findings point to a broader failure of service isolation, authentication, software integrity and least privilege.

*All testing described here was confined to a deliberately vulnerable, authorized lab. Screenshots are cropped from the original captures; no production systems or third-party data were involved.*
