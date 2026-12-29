"""Run with python -m unittest discover -s tools/motion -p 'test_benchmark.py'."""
import tempfile
import unittest
from pathlib import Path

import numpy as np
import benchmark as b


class Trial(unittest.TestCase):
    def test_frame_means_every_joint(self):
        errors = np.full((95, 16), .01)
        self.assertTrue(b.stats(errors)['target_met'])
        errors[:,15] = .201
        self.assertEqual(b.stats(errors)['frames_pass'], 0)
        self.assertAlmostEqual(b.stats(errors)['pck20'], 15/16)
        errors[:91,15] = .2
        self.assertTrue(b.stats(errors)['target_met'])
        errors[90,15] = .201
        self.assertFalse(b.stats(errors)['target_met'])
        errors[90,15] = np.nan
        with self.assertRaises(ValueError):
            b.stats(errors)

    def test_missing_legs_do_not_pass(self):
        phase = np.arange(200)/200
        blank = np.zeros((200,8,2))
        blank[:,7] = np.nan
        with self.assertRaises(ValueError):
            b.curve(phase,blank,[0])

    def test_normalization_retains_reach(self):
        xy = np.zeros((12,16,2))
        xy[:,:2,1] = 1
        xy[:,4,0] = .33
        scaled, size = b.normalize(55*xy+np.arange(12)[:,None,None])
        self.assertEqual(size,55)
        np.testing.assert_allclose(scaled,xy)
        xy[4,4,0] = .60
        self.assertFalse(b.stats(np.linalg.norm(scaled-xy,axis=-1))['frames_pass']==12)

    def test_reject_bad_captures(self):
        with tempfile.TemporaryDirectory() as t:
            out = Path(t)/'sprint.csv'
            rows = np.zeros((143, len(b.COLUMNS)))
            rows[:,0]=np.arange(143)
            rows[:,1]=np.arange(143)%25/25
            b.write_csv(out,b.COLUMNS,rows)
            np.testing.assert_allclose(b.read_engine(out),rows)
            for test in (rows[:-1],rows[::-1],np.vstack((rows[:99],rows[98:-1]))):
                b.write_csv(out,b.COLUMNS,test)
                with self.assertRaises(ValueError):
                    b.read_engine(out)
            rows[:,1]=.25
            b.write_csv(out,b.COLUMNS,rows)
            with self.assertRaises(ValueError):
                b.read_engine(out)

    def test_shots_split_by_time(self):
        with tempfile.TemporaryDirectory() as t:
            path = Path(t)
            b.unpack(b.LAB / 'Tracking.zip',path)
            _,_,train,summary = b.reference(path,path,True)
            phases,xy,test,held = b.reference(path,path)
            self.assertTrue(set(a[0] for a in train).isdisjoint(a[0] for a in test))
            self.assertLess(max(a[1] for a in train),min(a[1] for a in test))
            self.assertEqual(summary['leg_cycles']+held['leg_cycles'],587)
            self.assertEqual(held['shots'],10)
            true,_ = b.curve(phases,xy,np.arange(96)/96)
            same=np.concatenate((true,np.roll(true,48,axis=0)),axis=1)
            swapped=np.roll(same,48,axis=0)
            self.assertEqual(b.stats(np.linalg.norm(same-swapped,axis=2))['frames_pass'],0)
