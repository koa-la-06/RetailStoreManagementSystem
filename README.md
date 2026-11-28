# Online Retail Store Management System

An online retail store management system built with **Linux systems programming in C**. It manages inventory, customers and orders, and processes payments through a background daemon. Data lives in **MySQL** and the web interface is served by **Apache** using CGI.

> Mini project: Computer Science Engineering, Linux Systems Programming

---

## Table of Contents

1. [Features](#features)
2. [Technology Stack](#technology-stack)
3. [System Architecture](#system-architecture)
4. [Systems Programming Concepts Used](#systems-programming-concepts-used)
5. [Project Structure](#project-structure)
6. [Database Design](#database-design)
7. [Installation](#installation)
8. [Build and Run](#build-and-run)
9. [Usage Guide](#usage-guide)
10. [Order Lifecycle](#order-lifecycle)
11. [Testing](#testing)
12. [Security Notes](#security-notes)
13. [Known Limitations](#known-limitations)
14. [Future Work](#future-work)

---

## Features

**Customer**
- Register, log in and log out securely
- Browse and search products by name or category
- Add to cart, update quantities, check out
- Pay online (simulated gateway)
- View order history and track order status

**Admin**
- Secure admin login
- Add, modify and delete (deactivate) products
- Real-time stock levels; stock updates automatically when items sell
- Update order status (Packed, Shipped, Delivered)
- Reports: sales, revenue, top products, low-stock items, with CSV export
- Audit log of admin actions

---

## Technology Stack

| Layer | Technology |
|-------|-----------|
| Operating system | Linux (Ubuntu 22.04 / 24.04) |
| Language | C (gcc, C11) |
| Database | MySQL / MariaDB (libmysqlclient) |
| Web server | Apache2 with `mod_cgi` |
| Libraries | OpenSSL (hashing), pthreads, librt (POSIX message queues) |
| Tools | make, gdb, valgrind, git, curl |

---

## System Architecture

```
Browser --HTTP--> Apache --CGI--> auth.cgi / products.cgi / cart.cgi /
                                  orders.cgi / admin.cgi / reports.cgi
                                         |                    |
                                         v                    v
                                      MySQL         POSIX message queue
                                                              |
                                                              v
                                                       orderd (daemon)
                                                        |- worker threads
                                                        |- payment_sim (fork/exec + pipe)
                                                        |- audit/receipt files (flock)
```

- **CGI programs** handle each web request: parse input, check the session, run database operations, print HTML.
- **orderd** is a long-running daemon. It receives order IDs from the CGI programs through a message queue, runs the payment simulator, updates payment and order status, and logs results.
- **payment_sim** is a separate executable that decides whether a payment succeeds or fails and returns a transaction reference.

---

## Systems Programming Concepts Used

| Concept | Where it is used |
|---------|------------------|
| `fork`, `exec`, `wait` | orderd launches `payment_sim` for every payment |
| Pipes | orderd and `payment_sim` exchange order and result data |
| POSIX message queues | CGI programs hand off new orders to orderd |
| Daemonization | orderd detaches from the terminal (`setsid`, double fork) |
| Signals | `SIGTERM` / `SIGHUP` for shutdown and reload; `SIGCHLD` to reap children |
| Threads and mutexes | orderd worker pool processes orders in parallel |
| File I/O and locking | receipts and logs written with `open/write` and `flock` |
| File permissions | config file with DB credentials is mode `600`; daemon runs as a non-root user |
| Transactions | stock decrement and order creation are atomic in MySQL |

---

## Project Structure

```
retail-store/
├── src/
│   ├── db.c               # MySQL connection and prepared-statement helpers
│   ├── util.c             # CGI parsing, URL decoding, HTML escaping, hashing
│   ├── auth.c             # register, login, logout, session checks
│   ├── products.c         # product listing and admin CRUD
│   ├── cart.c             # cart operations
│   ├── orders.c           # checkout and order tracking
│   ├── reports.c          # reports and CSV export
│   ├── orderd.c           # background order/payment daemon
│   └── payment_sim.c      # simulated payment gateway
├── include/
│   ├── db.h
│   └── util.h
├── web/
│   ├── css/style.css
│   ├── templates/         # header.html, footer.html
│   └── index.html
├── sql/
│   ├── schema.sql
│   └── seed.sql
├── tests/
│   ├── test_cases.md
│   └── curl_scripts/
├── docs/
│   ├── design.pdf
│   ├── user_manual.pdf
│   ├── install_guide.pdf
│   └── diagrams/
├── config/
│   └── retail.conf.example
├── Makefile
└── README.md
```

---

## Database Design

| Table | Purpose | Key columns |
|-------|---------|-------------|
| `users` | Customers and admins | user_id, name, email (unique), password_hash, salt, role, created_at |
| `sessions` | Login sessions | token, user_id, expires_at |
| `products` | Inventory | product_id, name, description, price, stock_qty, category, active |
| `cart_items` | Current carts | user_id, product_id, qty |
| `orders` | Order headers | order_id, user_id, total, status, created_at, updated_at |
| `order_items` | Order lines | order_id, product_id, qty, unit_price |
| `payments` | Payment records | payment_id, order_id, amount, method, status, txn_ref, paid_at |
| `audit_log` | Admin action history | log_id, user_id, action, details, ts |

Example (excerpt from `sql/schema.sql`):

```sql
CREATE TABLE products (
  product_id INT AUTO_INCREMENT PRIMARY KEY,
  name VARCHAR(120) NOT NULL,
  description TEXT,
  price DECIMAL(10,2) NOT NULL CHECK (price > 0),
  stock_qty INT NOT NULL DEFAULT 0 CHECK (stock_qty >= 0),
  category VARCHAR(60),
  active TINYINT(1) NOT NULL DEFAULT 1
);
```

---

## Installation

### 1. Install dependencies

```bash
sudo apt update
sudo apt install build-essential apache2 mysql-server \
     libmysqlclient-dev libssl-dev git valgrind
```

### 2. Enable CGI in Apache

```bash
sudo a2enmod cgi
sudo systemctl restart apache2
```

### 3. Create the database

```bash
sudo mysql -e "CREATE DATABASE retail_store;"
sudo mysql -e "CREATE USER 'retail'@'localhost' IDENTIFIED BY 'change_me';"
sudo mysql -e "GRANT ALL ON retail_store.* TO 'retail'@'localhost';"
mysql -u retail -p retail_store < sql/schema.sql
mysql -u retail -p retail_store < sql/seed.sql
```

### 4. Configure credentials

```bash
sudo mkdir -p /etc/retail
sudo cp config/retail.conf.example /etc/retail/retail.conf
sudo nano /etc/retail/retail.conf      # set DB user, password, database
sudo chmod 600 /etc/retail/retail.conf
sudo chown www-data:www-data /etc/retail/retail.conf
```

---

## Build and Run

```bash
git clone https://github.com/koa-la-06/RetailStoreManagementSystem.git retail-store
cd retail-store
make                      # builds all CGI programs, orderd and payment_sim
sudo make install         # copies *.cgi to /usr/lib/cgi-bin and web files to /var/www/html
sudo ./bin/orderd         # start the daemon (daemonizes itself)
```

Open the store in a browser: `http://localhost/index.html`

Stop the daemon:

```bash
sudo pkill -TERM orderd
```

Default seeded admin account :

| Email | Password |
|-------|----------|
| admin@store.local | admin123 |

---

## Usage Guide

**As a customer**
1. Register, then log in.
2. Browse products and add items to the cart.
3. Open the cart, review the total, and check out.
4. Pay; the order moves to PAID if the payment succeeds.
5. Open *My Orders* to follow the status.

**As an admin**
1. Log in with the admin account.
2. *Products*: add, edit or deactivate items and adjust stock.
3. *Orders*: move orders through Packed, Shipped and Delivered.
4. *Reports*: view sales, revenue, top products and low stock; export CSV.

---

## Order Lifecycle

```
PLACED --> PAID --> PACKED --> SHIPPED --> DELIVERED
   |
   +--> CANCELLED (payment failed; stock is restored)
```

1. Checkout runs one MySQL transaction: lock product rows (`SELECT ... FOR UPDATE`), verify stock, decrement stock, create the order, commit.
2. The CGI sends the order ID to `orderd` through the message queue.
3. A worker thread runs `payment_sim`, records the result in `payments`, and updates the order status.
4. On failure the order is cancelled and stock is returned.

---

## Testing

- Test cases are listed in `tests/test_cases.md` (login, validation, stock edge cases, payment failure, permissions).
- Concurrency test: run two parallel `curl` loops buying the last unit. Exactly one must succeed and stock must never go negative.
- Memory checks: `valgrind --leak-check=full ./bin/<program>`
- Build with warnings enabled: `-Wall -Wextra`, with zero warnings expected.

---

## Security Notes

- Passwords are stored as salted SHA-256 hashes, never in plain text.
- All SQL uses prepared statements (protects against SQL injection).
- All HTML output is escaped (protects against XSS).
- Session tokens are random 32-byte values from `/dev/urandom` and expire.
- DB credentials live in a config file with mode `600`, not in source code.
- Role checks run on every admin endpoint, not only in the menu.

---

## Known Limitations

- The payment gateway is simulated; no real money or card data is handled.
- CGI starts a new process per request, which is simple but not the fastest design.
- No HTTPS configuration is included by default; enable it with Apache `mod_ssl` for any real deployment.

---

## Future Work

- Low-stock email or log notifications
- Product image upload
- Discount coupons
- Login rate limiting with shared memory
- Replace CGI with FastCGI for better performance

---

