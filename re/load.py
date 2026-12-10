import angr, logging
logging.getLogger('angr').setLevel(logging.ERROR); logging.getLogger('cle').setLevel(logging.ERROR); logging.getLogger('pyvex').setLevel(logging.ERROR)
DATA_IMG, DATA_RAM, DATA_SIZE = 0xBA4A4, 0x120000, 0x3E820
def project():
    return angr.Project('main_code.bin', auto_load_libs=False, main_opts={
        'backend': 'blob', 'arch': 'ARMCortexM', 'base_addr': 0, 'entry_point': 0x493c9,
        'segments': [(0, 0, DATA_IMG), (DATA_IMG, DATA_RAM, DATA_SIZE)]})
