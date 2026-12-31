# Copyright (c) 2021 Kai Zhu
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.


"""
test.py.

python test.py --verbose
"""

import http
import pathlib
import unittest

from sqlmath import (
    DB_STATE,
    INFINITY,
    LGBM_PREDICT_NORMAL,
    NAN,
    assert_error_thrown,
    assert_json_equal,
    assert_or_throw,
    db_close,
    db_exec,
    db_file_load,
    db_file_save,
    db_noop,
    db_open,
    db_table_import,
    jsbaton_get_int64,
    jsbaton_get_string,
    noop,
)


class TestCaseSqlmath(unittest.TestCase):
    """Custom TestCase."""

    def test_db_bind(self):
        """Test db_bind handling-behavior."""
        def test_db_bind_exec(ii, val_in, val_expect):
            for bind_list, sql in [
                [
                    [
                        val_expect, val_expect, 0,
                    ],
                    (
                        "SELECT 0;"
                        " SELECT ? AS c1, ? AS c2, ? AS c3, ? AS c4"
                        " UNION ALL SELECT ?1, ?2, ?3, ?4"
                        " UNION ALL SELECT ?1, ?2, ?3, ?4"
                    ),
                ],
                [
                    {
                        "k1": val_expect,
                        "k2": val_expect,
                        "k3": 0,
                    },
                    (
                        "SELECT 0;"
                        " SELECT $k1 AS c1, $k2 AS c2,"
                        "     $k3 AS c3, $k4 AS c4"
                        " UNION ALL SELECT :k1, :k2, :k3, :k4"
                        " UNION ALL SELECT @k1, @k2, @k3, @k4"
                    ),
                ],
            ]:
                # py r1: errors are checked once, by test_db_bind_val_in below
                if val_expect is Exception:
                    continue
                buf_actual = db_exec(
                    bind_list=bind_list,
                    db=db,
                    response_type="list",
                    sql=sql,
                )
                buf_expect = [
                    [
                        ["0"],
                        [0],
                    ],
                    [
                        ["c1", "c2", "c3", "c4"],
                        [val_expect, val_expect, 0, None],
                        [val_expect, val_expect, 0, None],
                        [val_expect, val_expect, 0, None],
                    ],
                ]
                assert_json_equal(buf_actual, buf_expect, {
                    "buf_actual": buf_actual,
                    "ii": ii,
                    "val_expect": val_expect,
                    "val_in": str(val_in),
                })

        # py r2 2026-12-18: "list" only - the error raises before
        # response_type is read; test_db_file_xxx pins the dict response
        def test_db_bind_val_in(ii, val_in, val_expect):
            if val_expect is Exception:
                assert_error_thrown(
                    lambda: db_exec(
                        bind_list=[val_in],
                        db=db,
                        sql="SELECT ? AS val",
                    ),
                    "inclusive-range|not JSON serializable",
                )
                return
            buf_actual = db_exec(
                bind_list=[val_in],
                db=db,
                response_type="list",
                sql="SELECT ? AS val",
            )[0][1][0]
            assert_json_equal(buf_actual, val_expect, {
                "buf_actual": buf_actual,
                "ii": ii,
                "val_expect": val_expect,
                "val_in": str(val_in),
            })
        db = db_open()
        # test datatype handling-behavior
        # py r1 2026-12-18: one row per jsbaton_set_value arm, plus boundaries;
        # non-empty bytes-like arms are in test_db_exec. py r9 KEPT rows the
        # mutation harness finds redundant: each documents its arm
        for ii, (val_in, val_expect) in enumerate([
            [None, None],
            [False, 0],
            [True, 1],
            [bytearray(b""), None],
            [b"", None],
            [{0: 0}, '{"0":0}'],
            [-1e-999, -0.0],
            [0.5, 0.5],
            [-0x8000000000000000, "-9223372036854775808"],
            [-0x8000000000000001, Exception],
            [-1, -1],
            [0, 0],
            [0x7fffffffffffffff, "9223372036854775807"],
            [0x8000000000000000, Exception],
            # py r7 2026-12-18: raw utf-8, as node, not \u00e9
            [[None, "\u00e9"], '[null,"\u00e9"]'],
            # py r4 2026-12-18: nested nan was stored as invalid json [NaN]
            [[NAN, -INFINITY], "[null,null]"],
            [memoryview(b""), None],
            ["", ""],
            ["\u0000\U0001f600\u0000", "\u0000\U0001f600\u0000"],
            ["a" * 9999, "a" * 9999],
            # r4 2026-12-31: subclasses of int, float, str bound as json text
            [http.HTTPStatus.OK, 200],
            [type("FloatX", (float,), {})(0.5), 0.5],
            [type("StrX", (str,), {})("a"), "a"],
            [noop, Exception],
        ]):
            test_db_bind_exec(ii, val_in, val_expect)
            test_db_bind_val_in(ii, val_in, val_expect)

    def test_db_close(self):
        """Test db_close handling-behavior."""
        db = db_open(":memory:")
        db_close(db)
        # py r1 2026-12-18: the finalizer ran, not just a python-side flag;
        # a stub detaching it still passes [py r2, KEPT]
        assert_or_throw(not db.finalize.alive, "not closed")
        # py r8 2026-12-18: guards keep a freed sqlite3* out of c
        assert_error_thrown(lambda: db_exec(db=db), "db is closed")
        assert_error_thrown(
            lambda: db_file_save(db=db, filename="x"),
            "db is closed",
        )

    def test_db_exec(self):
        """Test db_exec handling-behavior."""
        db = db_open(":memory:")
        # test null-case handling-behavior
        assert_error_thrown(
            lambda: db_exec(db=db),
            "syntax error",
        )
        # test empty-sql handling-behavior - 'PRAGMA noop' cut 2026-12-31
        for sql, val_expected in [
            ["", []],
            [" \n", []],
            [";;", []],
            ["-- aa", []],
            [";-- aa\n;SELECT 1 AS aa;;-- bb", [[{"aa": 1}]]],
        ]:
            assert_json_equal(db_exec(db=db, sql=sql), val_expected)
        # r5 2026-12-31: 1.0 bound as integer, so 1.0 / 2 was 0
        assert_json_equal(
            db_exec(
                bind_list=[0.0, 1.0, 1, True],
                db=db,
                response_type="list",
                sql="SELECT typeof(?1), ?2 / 2, ?3 / 2, typeof(?4)",
            )[0][1],
            ["real", 0.5, 0, "integer"],
        )
        # r4 2026-12-31: errmsg cut inside a utf-8 character raised
        # UnicodeDecodeError, losing the sql error
        for name in ("\u00e9" * 60, "a" + "\u00e9" * 60):
            sql = f'SELECT 1 FROM "{name}"'
            assert_error_thrown(
                lambda sql=sql: db_exec(db=db, sql=sql),
                "no such table",
            )
        # py r1 2026-12-18: python's own layer only - bytes, bytearray and
        # memoryview bind as blob [py r6]; test.mjs pins the c core.
        # r2 2026-12-18: memoryview segfaulted while "l" wrote 8 bytes into
        # int bufi; non-empty bytes-like rows here, empty ones in test_db_bind
        assert_json_equal(
            db_exec(
                bind_list=[
                    bytes("foob", "utf-8"),
                    bytearray("fooba", "utf-8"),
                    memoryview(bytes("foobar", "utf-8")),
                    # py r7: a 2nd memoryview pins its own buffer slot
                    memoryview(bytearray("fooba4", "utf-8")),
                ],
                db=db,
                response_type="list",
                # py r6 2026-12-18: typeof pins blob - a text bind passed CAST
                sql=(
                    "SELECT CAST(?1 AS TEXT) || typeof(?1),"
                    " CAST(?2 AS TEXT) || typeof(?2),"
                    " CAST(?3 AS TEXT) || typeof(?3),"
                    " CAST(?4 AS TEXT) || typeof(?4)"
                ),
            )[0][1],
            ["foobblob", "foobablob", "foobarblob", "fooba4blob"],
        )

    def test_db_file_xxx(self):
        """Test db_file_xxx handling-behavior."""
        db = db_open(":memory:")
        assert_error_thrown(
            lambda: db_file_load(db=db),
            "invalid filename None",
        )
        db_exec(
            db=db,
            sql="CREATE TABLE t01 AS SELECT 1 AS c01, 2 AS c02",
        )
        # py r2 2026-12-18: a file left by the last run passed a no-op save
        pathlib.Path(".test_db_file_xxx.sqlite").unlink(missing_ok=True)
        db_file_save(
            db=db,
            filename=".test_db_file_xxx.sqlite",
        )
        db = db_open(
            filename=":memory:",
        )
        db_file_load(
            db=db,
            filename=".test_db_file_xxx.sqlite",
        )
        val_actual = db_exec(
            db=db,
            sql="SELECT * FROM t01; SELECT * FROM t01",
        )
        val_expect = [[{"c02": 2, "c01": 1}], [{"c02": 2, "c01": 1}]]
        assert_json_equal(val_actual, val_expect)

    def test_db_noop(self):
        """Test db_noop handling-behavior."""
        # py r1 2026-12-18: one row per db_call branch, plus boundaries
        for val_in, val_expect in [
            [None, 0],
            [False, 0],
            [True, 1],
            [b"", Exception],
            [-2.0, -2],
            [0.5, Exception],
            [INFINITY, Exception],
            [NAN, Exception],
            [-0x8000000000000000, -0x8000000000000000],
            [-0x8000000000000001, Exception],
            [-1, -1],
            [0, 0],
            [0x7fffffffffffffff, 0x7fffffffffffffff],
            [0x8000000000000000, Exception],
            ["", ""],
            # r2 2026-12-18: a trailing NUL now round-trips
            ["\u0000", "\u0000"],
            ["\u0000\U0001f600\u0000", "\u0000\U0001f600\u0000"],
            ["a" * 9999, "a" * 9999],
        ]:
            if val_expect is Exception:
                assert_error_thrown(
                    lambda val_in=val_in: db_noop(None, val_in, None),
                    "invalid arg|integer",
                )
                continue
            baton = db_noop(None, val_in, None)[0]
            val_actual = (
                jsbaton_get_string(baton, 1)
                if isinstance(val_in, str)
                else str(jsbaton_get_int64(baton, 1))
            )
            assert_json_equal(val_actual, str(val_expect), {
                "val_actual": val_actual,
                "val_expect": val_expect,
                "val_in": val_in,
            })

    def test_db_open(self):
        """Test db_open handling-behavior."""
        # test null-case handling-behavior
        assert_error_thrown(lambda: db_open(None), "invalid filename")
        # py r7 2026-12-18: the filename reaches sqlite, as uri
        assert_error_thrown(
            lambda: db_open("file:.test_db_open_ro?mode=ro"),
            "unable to open",
        )

    def test_db_table_import(self):
        """Test db_table_import handling-behavior."""
        # xlsx needs sheetjs, node and browser only [owner 2026-12-19]
        assert_error_thrown(
            lambda: db_table_import(mode="xlsx"),
            "xlsx is node and browser only",
        )
        # mode omitted = csv, as node
        db = db_open(":memory:")
        db_table_import(db=db, table_name="__tt1", text_data="aa,bb\n1,2\n")
        assert_json_equal(
            db_exec(db=db, sql="SELECT * FROM __tt1;"),
            [[{"aa": "1", "bb": "2"}]],
        )
        db_close(db)

    def test_lgbm(self):
        """Test lgbm handling-behavior."""
        file_preb = "test_lgbm_preb.txt"
        file_test = "test_lgbm_binary.test"
        file_train = "test_lgbm_binary.train"
        sql_predict_table = f"""
CREATE TABLE __lgbm_table_preb AS
    SELECT
        DOUBLEARRAY_EXTRACT(__lgp, 0) AS _1
    FROM (
        SELECT
            LGBM_PREDICTFORTABLE(
                (SELECT model FROM __lgbm_state),   -- model
                {LGBM_PREDICT_NORMAL},     -- predict_type
                10,                         -- start_iteration
                25,                         -- num_iteration
                '',                         -- param_pred
                --
                _2,  _3,  _4,
                _5,  _6,  _7,  _8,
                _9,  _10, _11, _12,
                _13, _14, _15, _16,
                _17, _18, _19, _20,
                _21, _22, _23, _24,
                _25, _26, _27, _28,
                _29
            ) OVER (
                ORDER BY rowid ASC
                ROWS BETWEEN 0 PRECEDING AND 0 FOLLOWING
            ) AS __lgp
        FROM __lgbm_file_test
    );
        """
        sql_train_table = """
UPDATE __lgbm_state
    SET
        model = (
            SELECT
                LGBM_TRAINFROMTABLE(
                    -- param_train
                    (
                        'objective=binary'
                        || ' learning_rate=0.1' -- default=0.1
                        || ' max_depth=-1' -- default=-1
                        || ' metric=auc' -- default=""
                        || ' min_data_in_leaf=20' -- default=20
                        || ' num_class=1' -- default=1
                        || ' num_leaves=31' -- default=31
                        || ' verbosity=0' -- default=1
                    ),
                    50, -- num_iteration
                    10, -- eval_step
                    --
                    'max_bin=15', -- param_data
                    NULL, -- reference
                    --
                    _1,  _2,  _3,  _4,
                    _5,  _6,  _7,  _8,
                    _9,  _10, _11, _12,
                    _13, _14, _15, _16,
                    _17, _18, _19, _20,
                    _21, _22, _23, _24,
                    _25, _26, _27, _28,
                    _29
                )
            FROM __lgbm_file_train
        );
SELECT 1;
        """

        db = db_open(":memory:")
        for filename, table_name in [
            (file_preb, "__lgbm_file_preb"),
            (file_test, "__lgbm_file_test"),
            (file_train, "__lgbm_file_train"),
        ]:
            # ugly-hack - Fix unknown file-not-exist-bug in wheel.
            if not (
                DB_STATE["lgbm"]
                and pathlib.Path(filename).exists()
            ):
                # skipTest - a silent return read as a pass [r3 2026-12-18]
                self.skipTest(f"test_lgbm - {filename} - not exist")
            db_table_import(
                db=db,
                filename=filename,
                header_missing=True,
                mode="tsv",
                table_name=table_name,
            )
        db_exec(
            db=db,
            sql=f"""
-- lgbm - init
CREATE TABLE __lgbm_state(model BLOB);
INSERT INTO __lgbm_state(rowid) SELECT 1;
-- lgbm - train
{sql_train_table};
-- lgbm - predict
{sql_predict_table};
            """,
        )
        assert_json_equal(
            db_exec(
                db=db,
                sql="""
SELECT ROUND(_1, 8) AS _1 FROM __lgbm_table_preb;
                """,
            )[-1],
            db_exec(
                db=db,
                sql="""
SELECT ROUND(_1, 8) AS _1 FROM __lgbm_file_preb;
                """,
            )[-1],
        )


if __name__ == "__main__":
    unittest.main()
