"""Exercise the migration guard on isolated sources, without Git or openGauss."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
import sys
import unittest

import check_architecture as guard


class ArchitectureChecks(unittest.TestCase):
    def test_native_and_ddl(self):
        for name, text in [
            ("reader.cpp", "auto v = reader.load(ref); // native cursor"),
            ("reader.c", "UHeapFetch(rel, snapshot, tid);"),
            ("install.sql", "CREATE TABLE t(x int);\nCREATE FUNCTION f() RETURNS int "
                            "AS '$libdir/pgadj_p0','f' LANGUAGE C;\nREVOKE EXECUTE ON FUNCTION f() FROM PUBLIC;"),
        ]:
            self.assertFalse(list(guard.matches(Path(name), text)), name)

    def test_disallowed_sources(self):
        for name, text in [
            ("read.inc", "SPI_connect\n();"),
            ("meta.c", '#include "executor/spi.h"'),
            ("writer.hpp", "Dml dml;"),
            ("query.cpp", 'auto sql = "select * from t";'),
            ("install.sql", "DO $$ BEGIN NULL; END; $$;"),
            ("install.sql", "LANGUAGE plpgsql"),
            ("install.sql", "LANGUAGE SQL"),
            ("install.sql", "EXECUTE IMMEDIATE stmt;"),
        ]:
            with self.subTest(text=text):
                self.assertTrue(list(guard.matches(Path(name), text)))

    def test_strict_even_without_git_or_a_baseline(self):
        with TemporaryDirectory() as directory:
            root = Path(directory)
            port = root / "ports/opengauss/p0"
            tests = port / "tests"
            tests.mkdir(parents=True)
            script = tests / "check_architecture.py"
            script.write_bytes(Path(guard.__file__).read_bytes())
            for name in ("cypher_parser.c", "cypher_keywords.c", "names.inc", "hop_bounds.h"):
                source = root / "src/cypher" / name
                source.parent.mkdir(parents=True, exist_ok=True)
                source.touch()

            def check(status, *options):
                result = subprocess.run([sys.executable, str(script), *options],
                                        capture_output=True, text=True)
                self.assertEqual(result.returncode, status, result.stdout + result.stderr)

            native = port / "old.cpp"
            native.write_text("SPI_finish();\n")
            sql = port / "install.sql"
            body = "DO $old$\nBEGIN NULL; END;\n$old$;"
            sql.write_text(body)
            (tests / "fixture.sql").write_text("SELECT 1;")
            check(1)
            check(1, "--strict")
            sql.unlink()
            check(1)
            native.unlink()
            check(0)
            check(0, "--strict")
            source.write_text("SPI_connect();")
            check(1)


if __name__ == "__main__":
    unittest.main()
