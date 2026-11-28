# Design Decisions

- **CGI request parsing:** POST values are limited to 64 KiB; GET and POST are decoded with the first occurrence of a key retained.
- **Sessions:** session IDs are 64 hexadecimal characters from 32 random bytes and expire after two hours.
- **Password hashing:** passwords are SHA-256 hashes of `16-byte salt || UTF-8 password`; salts and hashes are stored as hexadecimal strings.
- **Ambiguous status:** checkout initially creates `PLACED`; the daemon changes it to `PAID` or `CANCELLED`.
- **Payment probability:** the simulator uses approximately 85% success; it prints no extra output.
- **Daemon queue:** `/retail_orders` is the POSIX message queue name used by CGI and daemon processes.
- **Reports:** day/week/month are calendar buckets selected by SQL date ranges; CSV exports use report-specific rows.
