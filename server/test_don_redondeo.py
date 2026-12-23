import importlib.util,unittest
s=importlib.util.spec_from_file_location('kb','Don-Conocimiento-ASUS.py');m=importlib.util.module_from_spec(s);s.loader.exec_module(m)
class Cases(unittest.TestCase):
 def test_user(self):
  q='7% de 210 sin decimales';self.assertEqual(m.route('auto',q),'calc');self.assertEqual(m.calculate(q)['result'],'15');self.assertEqual(m.calculate(q)['exact'],'14.7')
 def test_precision(self):
  self.assertEqual(m.calculate('¿Cuánto es el 7 por ciento de 210 con 2 decimales?')['result'],'14.70')
  self.assertEqual(m.calculate('redondea 2,5 a 0 decimales')['result'],'3')
  self.assertEqual(m.calculate('7% de 210 truncado sin decimales')['result'],'14')
 def test_normal(self):
  self.assertEqual(m.calculate('15% de 200')['result'],'30')
  self.assertEqual(m.calculate('variación porcentual de 80 a 100')['result'],'25')
  self.assertEqual(m.route('auto','cuánto es el plazo de revisión'),'search')
  self.assertEqual(m.route('auto','cuántas tareas pendientes tengo'),'tasks')
 def test_bad(self):
  for q in ['7% de 210 sin decimales y ejecutar ls','2**800','1/0','9 con 999 decimales','__import__("os")']:
   with self.assertRaises(ValueError):m.calculate(q)
if __name__=='__main__':unittest.main()
