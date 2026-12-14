import unittest, tempfile, json
from unittest.mock import patch
from pathlib import Path
import library as l

class Tests(unittest.TestCase):
    @patch('library.api')
    def test_metadata(self,api):
        url='https://i.scdn.co/image/small'
        images=[dict(width=640,url='https://i.scdn.co/image/big'),dict(width=160,url=url)]
        obj=dict(name='Long title '*17,uri='spotify:track:'+'a'*22,explicit=True,
                 duration_ms=183000,album=dict(images=images))
        api.return_value=dict(items=[dict(track=obj)])
        row=l.page('Liked Songs',0)['rows'][0]
        self.assertEqual(row['cover'],url)
        self.assertTrue(row['explicit'])
        self.assertEqual(row['duration'],183000)
        self.assertEqual(row['title'],obj['name'].strip())
        for invalid in ['http://i.scdn.co/abc','https://i.scdn.co.fake.org/a',
                        'https://i.scdn.co@example.org/a','https://i.scdn.co/{a,b}']:
            self.assertEqual(l.artwork(dict(images=[dict(url=invalid)])),'')

    @patch('library.api')
    def test_browse(self,api):
        track=dict(name='Song',album=dict(name='Set'),artists=[dict(name='Singer')],uri='spotify:track:'+'a'*22)
        playlist='spotify:playlist:'+'b'*22
        api.return_value=dict(items=[dict(item=track,added_at='2026-01-02T00:00:00Z'),dict(track=track),None,dict(item=dict(track,is_playable=False))],next='yes')
        result=l.page(playlist,6)
        self.assertTrue(result['more'])
        self.assertEqual(result['rows'][0]['added'],'2026-01-02T00:00:00Z')
        self.assertEqual(result['rows'][0]['album'],'Set')
        self.assertEqual([r['uri'] for r in result['rows']],[track['uri']]*2+['',''])
        api.assert_called_once_with('playlists/'+'b'*22+'/items?limit=6&offset=6')
        api.return_value=dict(items=[dict(track=track)])
        self.assertEqual(l.page('Liked Songs',0)['rows'][0]['sub'],'Singer')
        api.return_value=dict(items=[dict(album=dict(name='Set',uri='spotify:album:'+'c'*22))])
        self.assertEqual(l.page('Saved Albums',0)['rows'][0]['title'],'Set')
        self.assertRaises(l.Failure,l.page,'https://invalid/',0)

    @patch('library.api')
    def test_scroll(self,api):
        api.return_value=dict(items=[dict(name='Mix')]*24,total=63,
                              next='https://api.spotify.com/v1/me/playlists?offset=27')
        result=l.page('Playlists',0,24)
        self.assertEqual((len(result['rows']),result['cursor'],result['total']),(24,27,63))
        api.assert_called_once_with('me/playlists?limit=24&offset=0')

    @patch('library.api')
    def test_empty_page(self,api):
        api.side_effect=[dict(items=[],next='https://api.spotify.com/v1/me/playlists?offset=6'),
                         dict(items=[dict(name='Mix',uri='spotify:playlist:'+'a'*22)],next='more')]
        result=l.page('Playlists',0)
        self.assertEqual(result['offset'],6)
        self.assertEqual(result['rows'][0]['title'],'Mix')
        api.assert_called_with('me/playlists?limit=6&offset=6')

    @patch('library.subprocess.run')
    def test_selection(self,run):
        run.return_value.returncode=0
        run.return_value.stdout="  logged in: yes\n  active device: no"
        uri='spotify:playlist:'+'A'*22
        l.play(uri)
        self.assertEqual(run.call_args.args[0][-2:],['play',uri])
        self.assertRaises(l.Failure,l.play,'spotify:track:bad')
        self.assertEqual(run.call_count,3)
        self.assertEqual(run.call_args_list[1].args[0][-1],"activate")
        run.reset_mock()
        run.return_value.stdout="logged in: yes\nactive device: yes"
        l.play(uri)
        self.assertEqual(run.call_count,2)

    @patch('library.time.sleep')
    @patch('library.subprocess.run')
    def test_restore_before_selection(self,run,sleep):
        import subprocess
        run.side_effect=[subprocess.CompletedProcess([],0,s) for s in
                         ('logged in: no','logged in: yes','', '')]
        l.play('spotify:track:'+'A'*22)
        self.assertEqual([c.args[0][4] for c in run.call_args_list],
                         ['status','status','activate','play'])
        sleep.assert_called_once_with(1)

    @patch('library.request')
    def test_refresh(self,request):
        with tempfile.TemporaryDirectory() as d,patch.object(l,'AUTH',Path(d)/'test'):
            request.side_effect=[dict(access_token='a',refresh_token='b',expires_in=1),
                                 dict(access_token='c',expires_in=3600),dict(items=[])]
            l.exchange('client')
            self.assertEqual(l.api('me/tracks'),dict(items=[]))
            auth=json.loads(l.AUTH.read_text())
            self.assertEqual((auth['access'],auth['refresh']),('c','b'))
            self.assertEqual(l.AUTH.stat().st_mode & 0o777,0o600)
            cache=Path(d)/'cache-v1'
            cache.mkdir()
            (cache/'example').write_text('example')
            media=Path(d)/'cache-store'/'cache-v1'
            media.mkdir(parents=True)
            (media/'example').write_text('example')
            l.main(['logout'])
            self.assertFalse(media.exists())
            self.assertFalse(cache.exists())
            self.assertFalse(l.AUTH.exists())

if __name__=='__main__': unittest.main()
