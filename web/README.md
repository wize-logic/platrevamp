# Website

The public face of a server, branded **Pokemon Platinum Online**: what it is, where to get
the client, and the only way to get an account, because the login protocol has
no registration packet in it.

Two halves.

- `public/` is the whole site: static HTML and one stylesheet, no build step.
  Apache serves it.
- `../server.web` is a small Kotlin service on loopback. It answers `/api/`
  and nothing else: the registration form posts to it, and the front page asks
  it whether the servers are up. It writes the same row
  `server.login create-user` writes, through the same rules, so an account made
  here is an account the client can sign in with.

Apache proxies `/api/` to it and serves everything else from disk.

## Deploying

```bash
sudo ./web/deploy.sh
```

Builds `server.web`, installs it under `/opt/platrevamp/web` behind a systemd
unit, copies the site to `/var/www/platrevamp`, installs the virtual host and
reloads apache. Run it again after any change; it is idempotent. Pass
`--no-build` to install what is already built.

Configuration lands in `/etc/platrevamp/web.env`, taken from the repository `.env`
the first time and never overwritten after that. It needs the `LOGIN_DB_*`
values of the login database, which is where accounts live.

```bash
sudo systemctl status platrevamp-web
sudo journalctl -u platrevamp-web -f
```

## Developing

`./gradlew :server.web:run` serves `public/` itself on
<http://127.0.0.1:8088>, so the whole site works with no apache and no
deployment. That is what `PLATREVAMP_WEB_ROOT` is for; in production it is unset
and the service serves no files at all.

## Cloudflare

TLS is Cloudflare's. This origin speaks plain HTTP on port 80, so the DNS
record has to be proxied (orange cloud) and **Always Use HTTPS** turned on, or
visitors reach the site unencrypted.

For Full (strict) instead of Flexible, put a Cloudflare Origin Certificate at
`/etc/ssl/platrevamp/origin.pem` with its key beside it as `origin.key`, then
`sudo a2enmod ssl && sudo systemctl reload apache2`. The TLS virtual host in
`apache/platrevamp.conf` switches itself on once both files exist.

Restrict port 80 to Cloudflare at the firewall as well, or anyone who learns
the origin address can skip Cloudflare entirely:

```bash
for range in $(curl -s https://www.cloudflare.com/ips-v4) \
             $(curl -s https://www.cloudflare.com/ips-v6); do
  sudo ufw allow from "$range" to any port 80 proto tcp
done
```

`apache/zz-platrevamp-hardening.conf` turns the version banner off, so responses
say `Server: Apache` and nothing more. The site names no ports and no addresses
anywhere either; `/api/status` answers with two booleans.

Every request arrives from Cloudflare, so without `apache/cloudflare-remoteip.conf`
every visitor would look like the same few addresses, both in the logs and to
the registration rate limit, which is per address. Cloudflare adds ranges now and
then; `./web/update-cloudflare-ips.sh` regenerates that file, and a redeploy
installs it.

## The domain

`apache/platrevamp.conf` names `example.com`. Change `ServerName` and
`ServerAlias` for another domain and redeploy. It is the first enabled virtual
host, so it also answers for any name that matches nothing else, which is what
makes a bare IP request work.

## What registration enforces

- 3 to 32 characters, letters digits underscore hyphen, stored lowercase.
- 8 to 128 character password, typed twice, and it may not contain the account
  name.
- Five accounts an hour per address, twenty requests an hour per address
  whether or not they were accounts, and 120 accounts an hour across everybody.

The password never reaches the database in the shape the client sent it. What
arrives is a SHA-1, and the login server stores PBKDF2 over that with a salt of
its own, so the row is not the credential. The root [README](../README.md) has
the detail.
