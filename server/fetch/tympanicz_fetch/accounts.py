# Accounts for somebody new on the sync server: a normal user on Audiobookshelf and Navidrome with the same name and
# password, so that one sign-in is enough. Only the sync server may ask for this (POST /accounts), after an invite code.
import logging
import urllib.error

from .first_run import call

log = logging.getLogger(__name__)


class Accounts:
    def __init__(self, abs_url, navidrome_url, admin, admin_password, fetch_token):
        self.abs, self.navidrome = abs_url.rstrip("/"), navidrome_url.rstrip("/")
        self.admin, self.admin_password, self.fetch_token = admin, admin_password, fetch_token

    def logins(self, user, password):
        """{logins: {abs, music, fetch}, taken: [names of services where somebody else has that name]}. The addresses
        are the ports on this machine; the app puts the address in that it reaches the sync server on."""
        logins, taken = {}, []
        for key, name, port, sign_in, add in (("abs", "Audiobookshelf", 13378, self.abs_sign_in, self.abs_add),
                                              ("music", "Navidrome", 4533, self.navidrome_sign_in, self.navidrome_add)):
            try:
                if not sign_in(user, password):
                    admin = sign_in(self.admin, self.admin_password)
                    if not admin or not add(admin, user, password):
                        if admin:
                            taken.append(name)
                        else:
                            log.warning("%s: NAVIDROME_USER can't sign in there, so no account was made", name)
                        continue
                logins[key] = {"server": f"http://localhost:{port}", "username": user, "password": password}
            except (OSError, KeyError, TypeError) as e:
                log.warning("%s: no account made: %s", name, e)
        # Downloads go to everybody's music folder, so only the owner of the server gets those by themselves.
        if (user, password) == (self.admin, self.admin_password):
            logins["fetch"] = {"server": "http://localhost:8765", "token": self.fetch_token}
        return {"logins": logins, "taken": taken}

    @staticmethod
    def sign_in(url, user, password):
        try:
            return call(url, {"username": user, "password": password}, timeout=6)
        except urllib.error.HTTPError as e:
            if e.code != 401:
                raise
            return {}

    def abs_sign_in(self, user, password):
        return self.sign_in(f"{self.abs}/login", user, password).get("user", {}).get("accessToken")

    def abs_add(self, admin, user, password):
        names = {u["username"].lower() for u in call(f"{self.abs}/api/users", token=admin, timeout=6)["users"]}
        if user.lower() in names:
            return False
        call(f"{self.abs}/api/users", {"username": user, "password": password, "type": "user", "isActive": True}, admin, 6)
        return True

    def navidrome_sign_in(self, user, password):
        return self.sign_in(f"{self.navidrome}/auth/login", user, password).get("token")

    def navidrome_add(self, admin, user, password):
        try:
            call(f"{self.navidrome}/api/user", {"userName": user, "name": user, "password": password, "isAdmin": False}, admin, 6)
        except urllib.error.HTTPError as e:
            if e.code != 400:  # 400: the name is taken
                raise
            return False
        return True
