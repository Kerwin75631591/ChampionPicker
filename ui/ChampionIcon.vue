<script setup>
import {images,hero} from './resources'
import {ShieldHalf} from 'lucide-vue-next'
defineProps({championId:Number})
</script>
<template><span class="avatar"><img v-if="images[championId]" :src="images[championId]" alt="" draggable="false"><template v-else-if="championId>0">{{hero(championId)?.name.slice(0,3)||championId}}</template><ShieldHalf v-else :size="29"/></span></template>
