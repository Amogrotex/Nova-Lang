# requests: bundled HTTP example

This is an example included in the Nova checkout, not a separate Niv registry
package. It requires `curl`, `mktemp`, `rm`, and a POSIX-compatible shell.

```nova
import "requests";
let response = get("https://example.com", nil, 10);
print(response.status, response.ok, response.body);
```

`get(url, headers, timeout)`, `post(url, body, headers, timeout)`, `put`,
`delete`, and `post_json` return `{status, ok, body, headers}`. `status` is 0
when curl fails; HTTP error statuses such as 404 remain intact. Headers contain
lowercase keys from the final response (repeated keys keep the last value).
Bodies are byte strings and can contain NUL bytes. Headers must be a dictionary
of string values with simple alphanumeric, hyphen or underscore names; CR, LF,
and NUL are rejected in values. Timeout is nil or a numeric number of seconds
between 0 and 86400, where 0 means curl's unlimited timeout.

The helper quotes shell arguments, passes one URL, disables curl URL globbing
and user curl configuration, and limits requests and redirects to HTTP(S).
These protections do **not** make it safe to fetch arbitrary URLs supplied by
untrusted users: private and local network destinations are allowed, including
on redirects, and the client does not enforce a host policy. Apply a suitable
SSRF/network policy in the application. HTTP is unencrypted. Requests and
responses use temporary files; abrupt process termination can leave them on
disk. Shell, curl, and temp-file availability depend on the platform.

Run `python3 tests/test_requests.py` from the project root for a local-server
integration test; `tests/t15_requests_helpers.nv` also tests parsing and
validation in the differential suite.
