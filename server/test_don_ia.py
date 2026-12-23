import importlib.util, tempfile, sqlite3, unittest, json
from pathlib import Path
s=importlib.util.spec_from_file_location('ia', 'Don-IA-ASUS.py'); m=importlib.util.module_from_spec(s); s.loader.exec_module(m)
class Tests(unittest.TestCase):
    def test_actual_false_fields(self):
        note='Yo reviso el job de Databricks, es urgente. Mi analista confirma los indicadores de la semana. También preparar la cubicación del radier.'
        data={'tasks':[{'title':'Revisar el job','description':'Yo reviso el job de Databricks, es urgente.','priority':'high','owner':'me'},
        {'title':'Confirmar indicadores','description':'Mi analista confirma los indicadores de la semana.','priority':'high','owner':'analyst'},
        {'title':'Preparar cubicación','description':'También preparar la cubicación del radier.','priority':'high','owner':'me'}]}
        d=m.clean_drafts(data,note); self.assertEqual([(x['priority'],x['owner']) for x in d],[('high','me'),(None,'analyst'),(None,None)])
    def test_fabricated_description(self):
        d=m.clean_drafts({'tasks':[{'title':'Revisar planos','description':'Yo reviso planos, urgente'}]},'Daniela revisará los planos.')
        self.assertEqual((d[0]['priority'],d[0]['owner']),(None,None))
    def test_negation_and_named_owner(self):
        n='Daniela revisará la cubicación del radier; no es urgente.'
        d=m.clean_drafts({'tasks':[{'title':'Cubicación','description':n}]},n)
        self.assertEqual((d[0]['priority'],d[0]['owner']),(None,None))
    def test_shared_evidence_ambiguous(self):
        n='Yo revisar A y mi analista revisar B, alta'
        d=m.clean_drafts({'tasks':[{'title':'A','description':n},{'title':'B','description':n}]},n)
        self.assertTrue(all(x['priority'] is None and x['owner'] is None for x in d))
    def test_payload_compact(self):
        schema=m.payload('Prueba')['response_format']['json_schema']['schema']
        self.assertEqual(set(schema['properties']['tasks']['items']['required']),{'title','description'})
    def test_foco_actual(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/'db';m.BASE.init(p)
            records=[('a','high','me','pending'),('b','low','me','doing'),('c','high','analyst','pending'),('d','high','me','done'),('e','medium','me','pending')]
            for i,(key,priority,owner,status) in enumerate(records):
                m.BASE.apply(p,{'id':'op'+key,'task':dict(id=key,title=key,desc='contexto',created=100+i,priority=priority,owner=owner,status=status)})
            f=m.focus_context(p); self.assertEqual([x['id'] for x in f['suggestions']],['a','e','b'])
            self.assertEqual(f['limit'],3)
            with sqlite3.connect(p) as conn: self.assertTrue(all(t['focusDate'] is None for t in m.BASE.snapshot(conn)['tasks']))
    def test_rank_validation(self):
        rows=[{'id':'a','title':'a'},{'id':'b','title':'b'},{'id':'c','title':'c'}]
        self.assertEqual([x['id'] for x in m.validate_focus({'orden':[2,2,99,1]},rows,2)],['b','a'])
if __name__=='__main__': unittest.main()
