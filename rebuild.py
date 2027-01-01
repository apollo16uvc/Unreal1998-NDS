"""Rebuild one or all recovered DS project revisions without any existing ROM."""
from pathlib import Path
import argparse, hashlib, json, os, shutil, struct, subprocess, sys, zipfile

ROOT = Path(__file__).resolve().parent
PROJECTS = {'1':ROOT/'history/1','2':ROOT/'history/2','3':ROOT/'history/3','4':ROOT/'history/4','5':ROOT/'history/5','6':ROOT/'history/6','7':ROOT/'history/7','8':ROOT/'history/8','9':ROOT/'history/9','10':ROOT/'history/10','11':ROOT/'history/11','12':ROOT/'history/12','13':ROOT/'history/13','14':ROOT/'history/14','15':ROOT/'history/15','16':ROOT/'history/16','17':ROOT/'history/17','18':ROOT/'history/18','19':ROOT/'history/19','20':ROOT/'history/20','21':ROOT/'history/21','22':ROOT/'history/22','23':ROOT/'history/23','24':ROOT/'history/24','25':ROOT/'history/25','26':ROOT/'history/26','27':ROOT/'history/27','28':ROOT/'history/28','29':ROOT/'history/29','30':ROOT/'history/30','31':ROOT/'history/31','32':ROOT/'history/32','33':ROOT/'history/33','34':ROOT/'history/34','35':ROOT/'history/35','36':ROOT/'history/36','37':ROOT/'history/37','38':ROOT/'history/38','39':ROOT/'history/39','40':ROOT/'history/40','41':ROOT/'history/41','42':ROOT/'history/42','43':ROOT/'history/43','44':ROOT/'history/44','45':ROOT/'history/45','45a':ROOT/'history/45a','46':ROOT/'history/46','47':ROOT/'history/47','48':ROOT/'history/48','49':ROOT/'history/49','50':ROOT/'history/50','51':ROOT/'history/51','53':ROOT/'history/53','52':ROOT/'history/52','54':ROOT/'history/54','55':ROOT/'history/55','56':ROOT/'history/56','57':ROOT/'history/57','58':ROOT/'history/58','59':ROOT/'history/59','60':ROOT/'history/60','61':ROOT/'history/61','62':ROOT/'history/62','63':ROOT/'history/63','64':ROOT/'history/64','65':ROOT/'history/65','66':ROOT/'history/66','67':ROOT/'history/67','71':ROOT/'history/71','73':ROOT/'history/73','74':ROOT/'history/74','75':ROOT/'history/75','76':ROOT/'history/76','77':ROOT/'history/77','78':ROOT/'history/78','79':ROOT/'history/79','80':ROOT/'history/80','84':ROOT/'history/84','85':ROOT/'history/85','86':ROOT/'history/86','87':ROOT/'history/87','88':ROOT/'history/88','89':ROOT/'history/89','90':ROOT/'history/90','91':ROOT/'history/91','92':ROOT/'history/92','93':ROOT/'history/93','94':ROOT/'history/94','95':ROOT/'history/95','96':ROOT/'history/96','97':ROOT/'history/97','98':ROOT/'history/98','99':ROOT/'history/99','100':ROOT/'history/100','102':ROOT/'history/102','103':ROOT/'history/103','104':ROOT/'history/104','106':ROOT/'history/106','107':ROOT/'history/107','108':ROOT/'history/108','109':ROOT/'history/109','113':ROOT/'history/113','114':ROOT/'history/114','121':ROOT/'history/121','122':ROOT/'history/122','123':ROOT/'history/123','124':ROOT/'history/124','127':ROOT/'history/127','128':ROOT/'history/128','129':ROOT/'history/129','130':ROOT/'history/130','131':ROOT/'history/131','132':ROOT/'history/132','133':ROOT/'history/133','134':ROOT/'history/134','135':ROOT/'history/135','136':ROOT/'history/136','137':ROOT}
EXPECTED = {
 '137':'5574b1d109852e3b50be18a51f48e3db4a848af1cc38a5f77f8d797fb8f64c8d',
 '136':'01d7d2488532ce5144b74fccabc95baaa8fd9023521de7d6df2ff90211882b27',
 '135':'e1edd531206118969ef17de39d78fd7b87ae72612658da2792a2d0a8b05233ee',
 '134':'77fc88f8bff4aae6eb45fc462c55c83ed7893eb5fe76b38042ca0f5a740c90d6',
 '133':'110680d2f8034fea0930fdb8ed123ff779a5a8b113247bb501915afe5de20292',
 '132':'11ae6a5a1e46a40f487aea46738e9244d7dd00d4fe01c0931848cba4eaaa915c',
 '131':'3e52d166110cbed3e3186415469f414d55032d43d1743b1f8ca8bf588849e3dd',
 '130':'2a06fd92ac9a70b2d2e0eeeffb51174762518ed240c6e2f2e917003c799d30ad',
 '129':'2550a06d32826a4638eba579d1df89c9cae373d35954cf2bf71e51e9f6b9dff8',
 '128':'caa91a5408626d5bf0ba650f35fa2a89fff3ba0b7a38290a92d1ca86ce4f75c8',
 '127':'0202ae7048e94bd94c930950abac4aad7b9c44d3fecc9c59987957fb88ce7710',
 '124':'64de304636629e5434b6dabce574051a02d9a36273c748ca444af67c2ac5fe6a',
 '123':'5acd0c86dc3b332aa8a8b3977f9ac6cf495c1859a510fbc8096fe50a104eeebb',
 '122':'96ef9d5b2ba62cd86c72752d7b55b5a4e56b1d9f6592965b987c37097a271b52',
 '121':'ae72cb480252cccd30abf37036ee3473eb6851cefee39df3b18e281c286cd05c',
 '114':'082e043c2d6b92350ae2fb133e758b134cff55e28368425b6eb68e882b90c7ac',
 '113':'082e043c2d6b92350ae2fb133e758b134cff55e28368425b6eb68e882b90c7ac',
 '109':'c5b8044b6ecc4b8af77ff5174fdc8d9e9121007798484bb4dfaf08351680a39b',
 '108':'856345cdbd7dbe729e2bcdbab26cfbdac95ecde3404eb8cb7817dee1416ee95a',
 '107':'f9cc85d1c59aa627f7acdb9fafb8d7b690a9b19f81477c2c38a73cbcc2e3b53b',
 '106':'acfeab8306bebd4016775667c594e4fcd2ad70e343d2fa3bf692d3c4a1d235fa',
 '104':'df15c3e02df291f1b873a5b8a015c695d838f57cb7a5acfa9fb1b8467b200946',
 '103':'190feda13ff05584bb85f43de73abc885748afbea1e2695721fe42005bfdfb9a',
 '102':'598647ffbdc572fc3930d20e1c757a554dea595033e5322e81ff19130074f6d8',
 '100':'197c333f3b9c4ddbc5a07e4a425646c4775dc930664bcd25fc2f4ffbaba0399c',
 '99':'1442eb2af3d8de7e7195409068c34d14a24ae60e6b37b12d1f062953e43ce3d5',
 '98':'16895502c55af3f4deff8fea1655c67a720378b3a099726f3e0df31b9f231447',
 '97':'dc25e43378100ed6792910a9ec9c098d9384bb78e2a9c3b639ca3955c6879c40',
 '96':'b11c81b4dd6bbf7a370b327adf19879000e7fb5b721effc8e86daff7aaa7d3d3',
 '95':'9a8fae52196566d251b9547bf85e93c876067b40e5045c70d09de80a7207a8d5',
 '94':'325ee3e5c747e188069970d568e43b16c40cbfee8560c5b1da6e567b624ddedf',
 '93':'e727cef568ed552ee89ca427d4e2aeff48958822345e888287fa3b49a4ae8da4',
 '92':'317c3eb3fce02f0fd9607828f2ef145ce1481520f48e2e9aa28547ede40faf9b',
 '91':'feeace742072e30c0096f0e9a2341f28439d57a017d15065f66d0a425c5e5f0b',
 '90':'1f155796af1b67f72dae4dbb9de758d9b0b35fba6f5c3e1e42f1d6c33fc0fadf',
 '89':'82481ce056721e334a4d73a9058707ca0c2d3dae612b3cdba82049533af4221d',
 '88':'97b0e61b60382c350e48c1fde50ac59959ad3ce85bdf1f44735e52da3a04fca1',
 '87':'f201dd3126866b12fd2026d07ae3aee33d8ee023f185005677c5d552687f0078',
 '86':'cc498d6d10091a5e6b1a6ddf9b55184a67b636b873ba7a02d2ab637dc3f9b358',
 '85':'781f551bd4c8bd304d2cafab7ee9403e0302d54e804da346ed836d165a0b7df8',
 '84':'218e3be6125ac9e6318680e56aa4e5f919b7f9c08194cc17868154a8d29fd8d4',
 '80':'ae96053e577c2b2b04f315446d96efc848227837ebe7a918238f4ca615a32bdb',
 '79':'89905d0a64eab0d10cb1c3d462974fab8164c9f2e72cdf90b41da9de05c38d33',
 '78':'2e430b209596a891b4211621f0a4d68b364c29f71be61115c971884a350eef21',
 '77':'cb34e0a11c515cd6f00341a6cf4bc9ec6e9be846c541c1cd0481d8c3704d6886',
 '76':'f288a84b091e0aed2c28c971d82172399a161f7c003c40fa0b3285b080de5349',
 '75':'ed6f91c92bbee9bc832960614c8744b363cdd85c23cbc8f960073c3a82e3987c',
 '74':'053448c8e2ccbac56a35ed017fa6b808338f02062228a0add649ff7a319baec0',
 '73':'462ba46da8a8bae0f6d5719b6a9c0e47add93247b48323e285aa9f72b4c35c88',
 '71':'85784fb9b0a32ee8aaf1afe7f2ad2a3b6fd446a9aec375b1114a0f187e1632b1',
 '67':'b0e165b67e0460ea195df4e64a6638e3a31034e7aff15dd8445928e25639c3b7',
 '66':'69531fcee506b80296ffefffaba0eef13d07014738e28c7b4717d1f03cfff1a1',
 '65':'e115c5c4ce8dbc7578c3ff854209e6b5e256c96413026fe8de794eee3048b702',
 '64':'21134206102ab2c590a78f5dfb3cbd8f5c692fe49dc317df15e2ecf34c97a5b4',
 '63':'94f857bb6b647b373457020fce037728a34fe5284772d53dcd263eba4df0fe4a',
 '62':'b24feac989da4077e37de2ec6e95e79a06e66f699f01c4eaa66729db899cb39a',
 '61':'a7fb5f7205345a58da5653dcfd88f47392c71b8aabaf2e0bd8b7f04e3b00560c',
 '60':'863c6683aa2f9afa5a365a0e6807523bd9604e02bafa8f35ed0bdcb9bba197f3',
 '59':'730de100a06f5ca114ea9289dd58031908dc49b2b3b59b656c9634537ee349a0',
 '58':'695efbc5347aed73fef277889d8557521137f11022570845f5be5e68c764cda7',
 '57':'b5b94516298a809b84cf71037120fb5e5847458474555d30aa9d13e354b67072',
 '56':'5f8fc49f84bb23fe1584296bfcc77d97eb37d96d8bd48fed0592bec1413fb8d9',
 '55':'32d0f24e314878e8bc7c5df75aa723802c65a35f753abea1b62da2583b4fdc66',
 '54':'4ed283eb532fd44c13a93af2f00f5b48d5fe273cc9faaa7809cd97aa97518734',
 '52':'ea242d0caa635578745f5a2c05a5130fe62f5895cbfb87cd79d3b45ea933d99c',
 '53':'1cda26a628d1f45d4b0e102d445c68932479f47e7bd84f559ef17b75efc9ac72',
 '51':'fad68efd3d0de2ae02e7aaf535f7e71ef229cdbc9a292d4209b686d41da0f09b',
 '50':'82841a2fe628bb398996571575c17c4db9bea5cec7d729c79e1700782dfd2c5a',
 '49':'cf85b4cf0d37a95850d598fa23ecf71cd079e94b90fb454ec6f49d9b43d5b651',
 '48':'27d7d1807f15a0ce5dd248e8a97b48687b8c0502d282a65aa27e7b33fe4737c5',
 '47':'65cadcba970bc895ae1af9e7b3d96e005859a020e62bd4ce613466632383c7d5',
 '46':'7a42b56e77bd9046ef1669efbab358f539251463e365f20ce67ae4521223adb8',
 '45a':'670061e02f2fbc64bd31f64ef764be718aa1a217224e28018e02a89b21fb909b',
 '45':'e447b3222a1fe41301c82d4aece1243d2acb7dc04d5c998dcfd7a48221a13cb1',
 '44':'a806f1c716ad21d27c64250c61eac3aabadf47fbf4391f63b9a3ae175d0a8edc',
 '43':'0ff51609a873ffccc914f22b4dd590cf88477fb17b4ef5968afd6cab1b70f030',
 '42':'ad2fb1064408ec40027d6a4229ad720899425ccc5ac693fadb93c9cbcb33626a',
 '41':'b2e104e16175aea207990f56e4a97635d32ccfaf77fac24b548b18dc2b73d486',
 '40':'2fe1f5d64b18b671ababfeb4b88b16facf49bba45e7c0e9608a8af04e3f7b124',
 '39':'5de757c0fe57930e40685d074088bf318fa58c7fde84cbff3d5acce9babe4a04',
 '38':'0670801e934febe8d095224906b0db83099cf4a49041925ef948a47925b3f859',
 '37':'9c9050ab30c5b6a1966ce2a3b75db0ad913f843fa5a72d662cc125517dc790ea',
 '36':'eba0fe7f5fc65bcd1090fec54d6e1e54970b3f756aa83737c820bd844fd7c687',
 '35':'cbc260ffbc53e21a6cecd3c143bbe6de68fc823114888e328e83a0c006e4113f',
 '34':'94bc2c6315b467d1df9166f5f53ab95b1c69e41cab0a1644a1b1afc46e65f9b3',
 '33':'5c82e899f0d04a336fd99cf7e9ae551855b31e919e8a5744924c807b985f1e0f',
 '32':'c509a591c83af678bbe7db019e18dc55c807d8e20b3f193be6d3056572717092',
 '31':'fe77f9fa2c82db2ea46c6f1d7bd1f240ce29fe365df655a8d56f735d75ca5158',
 '30':'c15b10e55f3c43996f301be69cab8cbd22010f66b43450250db738af1b0856b5',
 '29':'0d2edd2e383f8a8dab9722d70afc1a007520f4dd99cd686714becebdded86ee4',
 '28':'55711053602c1ad7f6825e7a52139e5dc4690f93798e59c69f753103f005857a',
 '27':'e6c54e0f89e6e2a3d3f2cadb964a84440bcb3c1c2c2079a7de023dff1bdd528f',
 '26':'12cea9b72bcf8f96411684672558d04a7b70b50b008a271b88698d7e3b803da2',
 '25':'6c8f10e55f6d331cead5c0cdb1577cd754bf1d7d2caa652935d53bad91d3884b',
 '24':'1afb7907a2bbdf58d1da8fd8eb861e631bd2edc8a669d558335aa1534e6ecc5f',
 '23':'25b5c2fd39ae121457a24f78380ea1754086724469c937faf28b9a3d658bee79',
 '22':'381f535e07c1f9e74eaec425e3dd22b6883db794d4e659fb43c9626f9a7b2651',
 '21':'ee9d6228b876df52c6717f6264f8815f914fb3112c0e5bcd4a6b5ed04c5418fd',
 '20':'e1bc5eefb474bf7f4b5d6885e7f33cd01dbbd9d34537bbb576b5582cc5b11295',
 '19':'60a87e69a2d50a84d17754b3c807ba1043642c570cd83081889dd8ab5b283cb3',
 '18':'acd6f4bc5f0b534ed2a28db922e72cc15dd6cb090af63f1686684c7744af8587',
 '17':'cef218cd36d39d1fa35be0145fd11c212aeef6b6ebe9484496ea216fd6ba80e2',
 '16':'c219e71c33968904e5b49eb3cbdae80422805a391f4be71e9df7ab0ad2ea1378',
 '15':'4b429012eaecc99de07f4bb794ab031922b37b74ac600d50a5c44961b3208066',
 '14':'73d3e6d06a2e8fabab588117d31ad89261b8fefbb88db028d818944c3e276560',
 '13':'01ed31edad1dc0f8c76c78f731ac2918f51f327c8596f3b73bd2378b9f031b32',
 '12':'d0875c79a3a5a67dcd0011d84afe4b5f451e36db86149c1b7e3308cd11d683df',
 '11':'e451b186e0df9fdce09beb566e43f580f96fd82102cf402b74e2f0f51f394110',
 '10':'1ccb6d27f0b04dc1a08e3a9785eb8e3ccb4099a19149a4470a2a56bcf9873e78',
 '9':'df5ec19705cead81ebb02a8e4a3d9c71a4e6210522acab49436eebf337450509',
 '8':'1b045cf4bd81d26750ecf5d511b7061cd798648ffce17f51592445e6e5f0cc44',
 '7':'dbbc20f949e96cbbfa4c739c0a519da4063707534a517cff5a6a26c77e725a0f',
 '6':'7608b0798029bafa898abd39e2f75446dcc79eee75c39a66c4a3b8121f774abc',
 '5':'da81ca9b911679e0bcdf9a2b05cd8f1f228a3a36f11daca9ee7fe733d2652a9f',
 '4':'b8d6523494ae745e85eb59c8284c9922c6e082fbb2e05ee24cc5e2697e6837c8',
 '1':'143cef2ea8fbee0e9201561d37c030c404950e988f0f2a83a13ae11001d5eed5',
 '2':'569c9a4f585f22f9829543d3f290060665c12d07aba98ffa45d3a15596a9796e',
 '3':'303d558db71f3330985aaee3e7a5eb06a5a715586314c608ea5dfaa3c98fbfad',
}
HUD_DIGEST = '484fa8bc9a02d78f62af592d4303d81c02c94b6af3145c58901f2adf5f8ece2e'
SDK = 'skylyrac/blocksds@sha256:c5f19b95d9c2f312e6a68ea244d2ed5120203b4b82af9785937a349096f8e5e4'
LOCAL_ID = 'sha256:c3a00d8d04a7d6cca42113fdef00f8fb5e3210b5f3234b73aa01b17a41f70ac4'

def directory_order(rom, revision):
    """Canonicalize NitroFS folder IDs only. ndstool assigns these in host enumeration order."""
    nt,size=struct.unpack_from('<II',rom,64)
    old=bytes(rom[nt:nt+size])
    table=bytearray(old)
    offset,_,count=struct.unpack_from('<IHH',old)
    order=('maps','weapons','textures') if revision=='1' else ('textures','weapons','maps')
    found={}
    while old[offset]:
        tag=old[offset]
        n=tag&127
        name=old[offset+1:offset+1+n].decode('ascii')
        offset+=n+1
        if tag&128:
            directory,=struct.unpack_from('<H',old,offset)
            found[name]=(directory-0xf000,offset)
            offset+=2
    if count!=4 or set(found)!=set(order) or {i for i,_ in found.values()}!={1,2,3}:
        raise ValueError('Unexpected NitroFS layout. Check that the campaign assets were generated.')
    for new_id,name in enumerate(order,1):
        old_id,location=found[name]
        table[8*new_id:8*new_id+8]=old[8*old_id:8*old_id+8]
        struct.pack_into('<H',table,location,0xf000+new_id)
    rom[nt:nt+size]=table

def unpack_inputs(archive,root,revision):
    # The original inputs archive remains usable for every revision. Only
    # revision 10's two BG atlases, their optional AutoMag tiles and header differ.
    with zipfile.ZipFile(archive) as z:
        records=json.loads(z.read('index.json'))['3' if revision in ('4','5','6','7','8','9','10','11','12','13','14','15','16','17','18','19','20','21','22','23','24','25','26','27','28','29','30','31','32','33','34','35','36','37','38','39','40','41','42','43','44','45','45a','46','47','48','49','50','51','53','52','54','55','56','57','58','59','60','61','62','63','64','65','66','67','71','73','74','75','76','77','78','79','80','84','85','86','87','88','89','90','91','92','93','94','95','96','97','98','99','100','102','103','104','106','107','108','109','113','114','121','122','123','124','127','128','129','130','131','132','133','134','135','136','137') else revision]
        for name,digest in records.items():
            dest=root/'build'/name
            if not dest.resolve().is_relative_to((root/'build').resolve()):
                raise ValueError(name)
            data=z.read('files/'+digest)
            if hashlib.sha256(data).hexdigest()!=digest:
                raise ValueError(name)
            dest.parent.mkdir(exist_ok=True,parents=True)
            dest.write_bytes(data)
    if revision in ('10','11','12','13','14','15','16','17','18','19','20','21','22','23','24','25','26','27','28','29','30','31','32','33','34','35','36','37','38','39','40','41','42','43','44','45','45a','46','47','48','49','50','51','53','52','54','55','56','57','58','59','60','61','62','63','64','65','66','67','71','73','74','75','76','77','78','79','80','84','85','86','87','88','89','90','91','92','93','94','95','96','97','98','99','100','102','103','104','106','107','108','109','113','114','121','122','123','124','127','128','129','130','131','132','133','134','135','136','137'):
        pack=ROOT/'prebuilt'/('hud36.zip' if revision in ('36','37','38','39','40','41','42','43','44','45','45a','46','47','48','49','50','51','53','52','54','55','56','57','58','59','60','61','62','63','64','65','66','67','71','73','74','75','76','77','78','79','80','84','85','86','87','88','89','90','91','92','93','94','95','96','97','98','99','100','102','103','104','106','107','108','109','113','114','121','122','123','124','127','128','129','130','131','132','133','134','135','136','137') else 'hud10.zip')
        digest='694d07d6b05f694b7107f14f40223fd10b571a0d5c34a12edbf5f4354b28b41c' if revision in ('36','37','38','39','40','41','42','43','44','45','45a','46','47','48','49','50','51','53','52','54','55','56','57','58','59','60','61','62','63','64','65','66','67','71','73','74','75','76','77','78','79','80','84','85','86','87','88','89','90','91','92','93','94','95','96','97','98','99','100','102','103','104','106','107','108','109','113','114','121','122','123','124','127','128','129','130','131','132','133','134','135','136','137') else HUD_DIGEST
        if revision in ('38','39','40','41','42','43','44','45','45a','46','47','48','49','50','51','53','52','54','55','56','57','58','59','60','61','62','63','64','65','66','67','71','73','74','75','76','77','78','79','80','84','85','86','87','88','89','90','91','92','93','94','95','96','97','98','99','100','102','103','104','106','107','108','109','113','114','121','122','123','124','127','128','129','130','131','132','133','134','135','136','137'):
            pack=ROOT/'prebuilt/hud38.zip'
            digest='4d09bf8d8d2dd3b52726344d51cd69795a25b90267996699b35712d499476897'
        if hashlib.sha256(pack.read_bytes()).hexdigest()!=digest:
            raise ValueError('HUD pack failed its checksum')
        with zipfile.ZipFile(pack) as z:
            for name in ('hud_assets.h','nitrofs/textures/hud.bin','nitrofs/textures/mag-hud.bin',
                         'nitrofs/textures/touch.bin','nitrofs/textures/mag-touch.bin'):
                (root/'build'/name).write_bytes(z.read(name))
        (root/'build/nitrofs/textures/hud-pickups.bin').unlink(missing_ok=True)

    if revision in ('22','23','24','25','26','27','28','29','30','31','32','33','34','35','36','37','38','39','40','41','42','43','44','45','45a','46','47','48','49','50','51','53','52','54','55','56','57','58','59','60','61','62','63','64','65','66','67','71','73','74','75','76','77','78','79','80','84','85','86','87','88','89','90','91','92','93','94','95','96','97','98','99','100','102','103','104','106','107','108','109','113','114','121','122','123','124','127','128','129','130','131','132','133','134','135','136','137'):
        # The common input archive predates the A5I3 colour correction.
        with zipfile.ZipFile(ROOT/'prebuilt/particles22.zip') as z:
            for name,digest in {
                "vortex_effects.h": "5e76540cbf2df0db14a0764bb137052054cf9b28eaf39605604ace2959f762ad",
                "nitrofs/textures/effects.bin": "2c9186b793e370954aa6a58673ab1a95570001a6f7385063bb91613fefa6d092",
                "dispersion_assets.h": "15b50f28c16b5af1a72d00120ec8697cd2943ba9273aa36b7d2c8e1733ec6844"
            }.items():
                data=z.read(name)
                if hashlib.sha256(data).hexdigest()!=digest:
                    raise ValueError(name)
                (root/'build'/name).write_bytes(data)

def build(rev,args):
    root=PROJECTS[rev]
    def run(*cmd):
        subprocess.run(cmd,check=True,cwd=root)
    if args.inputs:
        unpack_inputs(args.inputs,root,rev)
    elif args.iso:
        run(sys.executable,'tools/build_assets.py','--iso',args.iso.resolve(),
            '--source',args.engine.resolve(),'--asset-root',args.assets.resolve())
    if not args.verify_only:
        for f in ('package_data.h','bsp_data.h','nitrofs/maps/vortex.uds','audio/vortex.s3m'):
            if not (root/'build'/f).is_file():
                raise SystemExit('Missing build/'+f+'. Supply --inputs or --iso and --engine.')
        result=root/'unreal-ds.nds'
        if result.exists() and result.stat().st_nlink>1:result.unlink()
        # The pinned SDK image contains no Python interpreter.
        if rev in ('6','7','8','9','10','11','12','13','14','15','16','17','18','19','20','21','22','23','24','25','26','27','28','29','30','31','32','33','34','35','36','37','38','39','40','41','42','43','44','45','45a','46','47','48','49','50','51','53','52','54','55','56','57','58','59','60','61','62','63','64','65','66','67','71','73','74','75','76','77','78','79','80','84','85','86','87','88','89','90','91','92','93','94','95','96','97','98','99','100','102','103','104','106','107','108','109','113','114','121','122','123','124','127','128','129','130','131','132','133','134','135','136','137') and not args.low_disk:
            run(sys.executable,'tools/prepare_sfx.py')
            if rev in ('7','8','9','10','11','12','13','14','15','16','17','18','19','20','21','22','23','24','25','26','27','28','29','30','31','32','33','34','35','36','37','38','39','40','41','42','43','44','45','45a','46','47','48','49','50','51','53','52','54','55','56','57','58','59','60','61','62','63','64','65','66','67','71','73','74','75','76','77','78','79','80','84','85','86','87','88','89','90','91','92','93','94','95','96','97','98','99','100','102','103','104','106','107','108','109','113','114','121','122','123','124','127','128','129','130','131','132','133','134','135','136','137'):
                run(sys.executable,'tools/prepare_music.py')
        if rev in ('11','12','13','14','15','16','17','18','19','20','21','22','23','24','25','26','27','28','29','30','31','32','33','34','35','36','37','38','39','40','41','42','43','44','45','45a','46','47','48','49','50','51','53','52','54','55','56','57','58','59','60','61','62','63','64','65','66','67','71','73','74','75','76','77','78','79','80','84','85','86','87','88','89','90','91','92','93','94','95','96','97','98','99','100','102','103','104','106','107','108','109','113','114','121','122','123','124','127','128','129','130','131','132','133','134','135','136','137'):
            run(sys.executable,'tools/prepare_visibility.py')
        if rev in ('14','15','16','17','18','19','20','21','22','23','24','25','26','27','28','29','30','31','32','33','34','35','36','37','38','39','40','41','42','43','44','45','45a','46','47','48','49','50','51','53','52','54','55','56','57','58','59','60','61','62','63','64','65','66','67','71','73','74','75','76','77','78','79','80','84','85','86','87','88','89','90','91','92','93','94','95','96','97','98','99','100','102','103','104','106','107','108','109','113','114','121','122','123','124','127','128','129','130','131','132','133','134','135','136','137'):
            run(sys.executable,'tools/prepare_lighting.py')
        if rev in ('44','45','45a','46','47','48','49','50','51','53','52','54','55','56','57','58','59','60','61','62','63','64','65','66','67','71','73','74','75','76','77','78','79','80','84','85','86','87','88','89','90','91','92','93','94','95','96','97','98','99','100','102','103','104','106','107','108','109','113','114','121','122','123','124','127','128','129','130','131','132','133','134','135','136','137'):
            run(sys.executable,'tools/prepare_character_strips.py')
        if rev in ('43','44','45','45a','46','47','48','49','50','51','53','52','54','55','56','57','58','59','60','61','62','63','64','65','66','67','71','73','74','75','76','77','78','79','80','84','85','86','87','88','89','90','91','92','93','94','95','96','97','98','99','100','102','103','104','106','107','108','109','113','114','121','122','123','124','127','128','129','130','131','132','133','134','135','136','137'):
            run(sys.executable,'tools/prepare_weapon_strips.py')
        if rev in ('86','87','88','89','90','91','92','93','94','95','96','97','98','99','100','102','103','104','106','107','108','109','113','114','121','122','123','124','127','128','129','130','131','132','133','134','135','136','137'):
            for suffix in ('pvs','lit','models','sky','fx'):
                run(sys.executable,'tools/prepare_lighting.py','build/nitrofs/maps/nyleve.'+suffix)
            run(sys.executable,'tools/prepare_world_links.py')
            (root/'build/nitrofs/textures').mkdir(parents=True,exist_ok=True)
            run(sys.executable,'tools/menu79.py')
            if rev in ('124','127','128','129','130','131','132','133','134','135','136','137'):
                run(sys.executable,'tools/texture124.py')
        if args.native:
            run('make','-j2','all','symbols')
        elif args.low_disk:
            run(sys.executable,'tools/build_sdk_low_disk.py','-j2','all','symbols')
        else:
            local=subprocess.run(['docker','image','inspect',LOCAL_ID],stdout=subprocess.DEVNULL,
                                 stderr=subprocess.DEVNULL).returncode==0
            uid=['--user',f'{os.getuid()}:{os.getgid()}'] if hasattr(os,'getuid') else []
            run('docker','run','--rm','--network=none',*uid,'-v',f'{root}:/work','-w','/work',
                LOCAL_ID if local else SDK,'make','-j2','all','symbols')
    result=root/'unreal-ds.nds'
    data=bytearray(result.read_bytes())
    if not args.verify_only:
        directory_order(data,rev)
        result.write_bytes(data)
    digest=hashlib.sha256(data).hexdigest()
    match=digest==EXPECTED[rev]
    print('MATCH' if match else 'DIFFERENT',digest,result,flush=True)
    return match

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('revision',choices=['1','2','3','4','5','6','7','8','9','10','11','12','13','14','15','16','17','18','19','20','21','22','23','24','25','26','27','28','29','30','31','32','33','34','35','36','37','38','39','40','41','42','43','44','45','45a','46','47','48','49','50','51','53','52','54','55','56','57','58','59','60','61','62','63','64','65','66','67','71','73','74','75','76','77','78','79','80','84','85','86','87','88','89','90','91','92','93','94','95','96','97','98','99','100','102','103','104','106','107','108','109','113','114','121','122','123','124','127','128','129','130','131','132','133','134','135','136','137','all'],nargs='?',default='137')
    mode=p.add_mutually_exclusive_group()
    mode.add_argument('--verify-only',action='store_true')
    mode.add_argument('--inputs',type=Path,help='Generated input archive, for a clean build without the PC files')
    mode.add_argument('--iso',type=Path,help='Original PC disc for a full asset conversion')
    p.add_argument('--engine',type=Path,help='RedPandaProjects UnrealEngine source directory')
    p.add_argument('--assets',type=Path,default=ROOT/'local/pc',help='Extracted PC data directory')
    backend=p.add_mutually_exclusive_group()
    backend.add_argument('--native',action='store_true',help='Run make with an installed BlocksDS SDK')
    backend.add_argument('--low-disk',action='store_true',help='Use the recovered VFS Docker helper on Linux')
    args=p.parse_args()
    if args.iso and not args.engine:p.error('--iso also needs --engine')
    revisions=PROJECTS if args.revision=='all' else [args.revision]
    outcomes=[build(rev,args) for rev in revisions]
    sys.exit(0 if all(outcomes) else 1)
