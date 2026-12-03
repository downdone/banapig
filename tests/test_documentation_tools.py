"""Broken-navigation and privacy failures must be caught before publishing."""
from pathlib import Path
import sys
import json
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
from check_docs import check, targets, catalog_errors
from check_document_privacy import inspect


class DocumentationToolsTests(unittest.TestCase):
    def test_moved_document_and_unindexed_contract_fail(self):
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);(root/'docs').mkdir()
            (root/'README.md').write_text('[Docs](docs/README.md)',encoding='utf-8')
            (root/'docs/README.md').write_text('[Moved](old-name.md)',encoding='utf-8')
            (root/'docs/contract.md').write_text('# Contract',encoding='utf-8')
            _,errors=check(root,['README.md','docs/README.md','docs/contract.md'])
            self.assertEqual(2,len(errors))
            (root/'docs/README.md').write_text('[Current](contract.md)',encoding='utf-8')
            self.assertEqual([],check(root,['README.md','docs/README.md','docs/contract.md'])[1])

    def test_external_anchor_code_and_reference_links(self):
        text='[Online](https://example.org)\n[Here](#here)\n[ref]: current.md\n```text\n[example](not-a-file.md)\n```\n'
        self.assertEqual(['https://example.org','#here','current.md'],targets(text))

    def test_escape_outside_repository_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);(root/'README.md').write_text('[Outside](../private.md)',encoding='utf-8')
            self.assertEqual(1,len(check(root,['README.md'])[1]))

    def test_heading_rename_breaks_link_even_when_file_exists(self):
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);(root/'docs').mkdir()
            (root/'README.md').write_text('[Docs](docs/README.md)')
            page=root/'docs/README.md';page.write_text('# Current\n\n[Section](#current)')
            self.assertEqual([],check(root,['README.md','docs/README.md'])[1])
            page.write_text('# Renamed\n\n[Section](#current)')
            self.assertTrue(any('broken heading link' in message for _,message in check(root,['README.md','docs/README.md'])[1]))

    def test_catalog_requires_coverage_and_one_live_owner(self):
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);(root/'docs').mkdir()
            (root/'docs/current.md').write_text('# Contract',encoding='utf-8')
            path=root/'docs/documentation.json'
            catalog={'schema':1,'documents':[{'path':'docs/current.md','kind':'contract'}],
                     'owners':[{'topic':'ui','path':'docs/current.md'}],'retired':[]}
            path.write_text(json.dumps(catalog));self.assertEqual([],catalog_errors(root))
            (root/'docs/extra.md').write_text('# Unregistered')
            self.assertTrue(any('unregistered' in message for _,message in catalog_errors(root)))
            (root/'docs/extra.md').unlink();catalog['owners']*=2;path.write_text(json.dumps(catalog))
            self.assertTrue(any('duplicate topic owner' in message for _,message in catalog_errors(root)))
            catalog['owners']=catalog['owners'][:1];catalog['documents'][0]['kind']='history';path.write_text(json.dumps(catalog))
            self.assertTrue(any('not authoritative' in message for _,message in catalog_errors(root)))

    def test_catalog_rejects_retired_resurrection_and_stale_contract(self):
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);(root/'docs').mkdir();(root/'src').mkdir()
            (root/'docs/history.md').write_text('# History');(root/'docs/current.md').write_text('# Contract')
            catalog={'schema':1,'documents':[{'path':'docs/current.md','kind':'contract'},{'path':'docs/history.md','kind':'history'}],
                     'owners':[],'retired':[{'path':'docs/old.md','replacement':'docs/history.md'}]}
            path=root/'docs/documentation.json';path.write_text(json.dumps(catalog));self.assertEqual([],catalog_errors(root))
            (root/'docs/old.md').write_text('# Old')
            self.assertTrue(any('retired document restored' in message for _,message in catalog_errors(root)))
            (root/'docs/old.md').unlink();(root/'src/Example.cpp').write_text('// spec: docs/history.md')
            self.assertTrue(any('CONTRACT spec is not current' in message for _,message in catalog_errors(root)))
            (root/'src/Example.cpp').write_text('// spec: docs/current.md');self.assertEqual([],catalog_errors(root))

    def test_private_value_is_never_returned_in_report(self):
        value='ExamplePerson'
        findings=inspect('README.md',('C:/Users/'+value+'/workspace').encode())
        self.assertTrue(findings)
        self.assertNotIn(value,repr(findings))
        self.assertEqual([],inspect('README.md',b'Data directory: %LOCALAPPDATA%/Banapig'))


if __name__=='__main__':unittest.main()
