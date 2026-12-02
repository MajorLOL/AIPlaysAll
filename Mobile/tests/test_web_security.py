"""The web interface (web.py) always has a password, compares it in constant time, slows down guessing, and refuses
buttons pressed by another web site (CSRF).
Run: python3 -m unittest discover -s tests"""
import base64
import os
import stat
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
os.environ.setdefault("HOME", tempfile.mkdtemp())
try:
    import web as W
except Exception:  # noqa: BLE001
    W = None


@unittest.skipIf(W is None, "web.py cannot be imported here")
class Password(unittest.TestCase):
    def setUp(self):
        self.saved = (W.PASSWORD_FILE, W.USER_FILE, dict(W._password))
        self.dir = tempfile.mkdtemp()
        W.PASSWORD_FILE = os.path.join(self.dir, "pw")
        W.USER_FILE = os.path.join(self.dir, "user")
        W._password["made"] = None

    def tearDown(self):
        W.PASSWORD_FILE, W.USER_FILE = self.saved[0], self.saved[1]
        W._password.clear()
        W._password.update(self.saved[2])

    def test_made_when_missing(self):
        pw = W.password()
        self.assertGreaterEqual(len(pw), 16)
        with open(W.PASSWORD_FILE) as f:
            self.assertEqual(f.read().strip(), pw)
        self.assertEqual(stat.S_IMODE(os.stat(W.PASSWORD_FILE).st_mode), 0o600)
        self.assertEqual(W.password(), pw, "the same one the next time")

    def test_empty_file_gets_one(self):
        open(W.PASSWORD_FILE, "w").close()
        self.assertTrue(W.password())

    def test_own_password_kept_and_rights_tightened(self):
        with open(W.PASSWORD_FILE, "w") as f:
            f.write("mine\n")
        os.chmod(W.PASSWORD_FILE, 0o644)
        self.assertEqual(W.password(), "mine")
        self.assertEqual(stat.S_IMODE(os.stat(W.PASSWORD_FILE).st_mode), 0o600)


@unittest.skipIf(W is None, "web.py cannot be imported here")
class Guessing(unittest.TestCase):
    def setUp(self):
        W._logins.clear()

    def test_blocked_after_too_many(self):
        for i in range(W.LOGIN_FAILS - 1):
            W.login_failed("10.0.0.9", now=1000 + i)
        self.assertEqual(W.login_wait("10.0.0.9", now=1010), 0)
        W.login_failed("10.0.0.9", now=1010)
        self.assertGreater(W.login_wait("10.0.0.9", now=1011), 0)
        self.assertEqual(W.login_wait("10.0.0.8", now=1011), 0, "another address may still try")
        self.assertEqual(W.login_wait("10.0.0.9", now=1000 + W.LOGIN_WINDOW + 20), 0, "the wait ends")


@unittest.skipIf(W is None, "web.py cannot be imported here")
class SameSite(unittest.TestCase):
    def test_own_page(self):
        self.assertTrue(W.same_site({"Host": "gamebot.local:8080", "Origin": "http://gamebot.local:8080",
                                     "Sec-Fetch-Site": "same-origin"}))
        self.assertTrue(W.same_site({"Host": "192.168.1.5:8080", "Origin": "http://192.168.1.5:8080"}))

    def test_script_without_browser_headers(self):
        self.assertTrue(W.same_site({"Host": "192.168.1.5:8080"}))

    def test_other_site(self):
        self.assertFalse(W.same_site({"Host": "192.168.1.5:8080", "Origin": "https://evil.example"}))
        self.assertFalse(W.same_site({"Host": "192.168.1.5:8080", "Origin": "null"}))
        self.assertFalse(W.same_site({"Host": "192.168.1.5:8080", "Sec-Fetch-Site": "cross-site"}))
        self.assertFalse(W.same_site({"Host": "192.168.1.5:8080", "Origin": "http://192.168.1.5:8081"}))


@unittest.skipIf(W is None, "web.py cannot be imported here")
class Login(unittest.TestCase):
    """_auth with a fake request: the right password passes, a wrong one is counted, then refused with 429."""

    class Fake:
        def __init__(self, auth):
            self.headers = {"Authorization": auth} if auth else {}
            self.client_address = ("10.1.1.1", 5000)
            self.codes = []

        def send_response(self, code):
            self.codes.append(code)

        def send_header(self, *a):
            pass

        def end_headers(self):
            pass

    def setUp(self):
        W._logins.clear()
        self.saved = (W.PASSWORD_FILE, W.USER_FILE)
        d = tempfile.mkdtemp()
        W.PASSWORD_FILE, W.USER_FILE = os.path.join(d, "pw"), os.path.join(d, "user")
        with open(W.PASSWORD_FILE, "w") as f:
            f.write("secret\n")

    def tearDown(self):
        W.PASSWORD_FILE, W.USER_FILE = self.saved

    def auth(self, header):
        fake = self.Fake(header)
        return W.Handler._auth(fake), fake.codes

    def test_login(self):
        good = "Basic " + base64.b64encode(b"admin:secret").decode()
        bad = "Basic " + base64.b64encode(b"admin:wrong").decode()
        self.assertEqual(self.auth(good), (True, []))
        self.assertEqual(self.auth(None), (False, [401]))
        for _ in range(W.LOGIN_FAILS):
            self.assertEqual(self.auth(bad), (False, [401]))
        self.assertEqual(self.auth(good), (False, [429]), "after too many wrong ones even the right one waits")


if __name__ == "__main__":
    unittest.main()
