"""Mutation checks on the real trace, not an alternate execution oracle."""
from importlib.util import spec_from_file_location,module_from_spec
from pathlib import Path
import re,unittest
here=Path(__file__).resolve().parent
spec=spec_from_file_location('startup_check',here/'check.py'); q=module_from_spec(spec);spec.loader.exec_module(q)
class MutationTest(unittest.TestCase):
    def setUp(self):
        self.log=(here/'continue.log').read_text()
        q.oracle(self.log)
    def check_rejects(self,pattern,sub):
        bad,n=re.subn(pattern,sub,self.log,count=1)
        self.assertEqual(n,1)
        with self.assertRaises(ValueError):q.oracle(bad)
    def test_wrong_saved_return(self):self.check_rejects(r'stacked=[0-9a-f]{8}','stacked=12345678')
    def test_wrong_call_dest(self):self.check_rejects(r'(THROTTLE_WOW32_RUN:state n=10 ip=)[0-9a-f]{8}',r'\g<1>deadbeef')
    def test_not_executed(self):self.check_rejects(r'THROTTLE_WOW32_RUN:state n=11 ','dropped ')
    def test_fabricated_opcode(self):self.check_rejects(r'(THROTTLE_WOW32_RUN:state n=2 [^\n]*?byte=)[0-9a-f]{2}',r'\g<1>ff')
    def test_omitted_service_marker(self):
        self.log=(here/'reserve-435.log').read_text()
        self.check_rejects('THROTTLE_WOW32_RUN:gateway-return','removed')
    def test_wrong_service_result(self):
        self.log=(here/'reserve-435.log').read_text()
        self.check_rejects('ntalloc-wine status=00000000','ntalloc-wine status=c0000001')
    def test_wrong_allocation_backing(self):
        self.log=(here/'commit-463.log').read_text()
        self.check_rejects(r'state=00001000 protect=00000004','state=00002000 protect=00000004')
    def test_commit_without_reserve_query(self):
        self.log=(here/'commit-463.log').read_text()
        self.check_rejects('ntalloc-mapped','bad-mapping')
if __name__=='__main__':unittest.main()
